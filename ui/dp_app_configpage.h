/**
 * @file dp_app_configpage.h
 * @brief Configuration page — communication setup, interlock limits, DAC config.
 *
 * Access: ADMIN and DEVELOPER roles only (minRole=1 in HomeWindow NAV_ENTRIES).
 *
 * Three tabs share a Configuration Status panel and a footer:
 *   Tab 0 "Communication Configuration" — port settings for Config and Health ports.
 *   Tab 1 "Interlock Limits"            — user_min and user_max per ADC parameter.
 *   Tab 2 "DAC Configuration"           — user_value per DAC parameter.
 *
 * Communication Configuration tab:
 *   Settings are read from settings.ini on show and saved back to settings.ini
 *   when the user clicks Apply.  After saving, the ProductWrapper ports are
 *   reconfigured and re-opened using the new settings.
 *
 * Interlock / DAC tabs:
 *   Update sequence:
 *     1. Validate all rows.
 *     2. Write to hardware via ProductWrapper::writeRegister().
 *     3. Save to config_interlock_limits / config_dac_runtime.
 *     4. Update config_summary.
 *
 *   Verify sequence:
 *     Read back from hardware and compare against the last sent values.
 *     Results appended to Configuration Status panel and written to log file.
 *
 * Configuration Status log file:
 *   ./Reports/<yyyy-MM-dd>/dp_app_configuration_<hhmmss>.log
 *   Format: hh:mm:ss:zzz;parameter_name;written_value;readback_value;MATCH/MISMATCH
 */

#ifndef DP_APP_CONFIGPAGE_H
#define DP_APP_CONFIGPAGE_H

#include "common/Types.h"

#include <QWidget>
#include <QString>
#include <QVector>

QT_BEGIN_NAMESPACE
namespace Ui { class ConfigurationPage; }
QT_END_NAMESPACE

class ProductWrapper;
class QSpinBox;
class QLabel;

/**
 * @class ConfigurationPage
 * @brief Configuration page embedded in HomeWindow as stkPages[2].
 */
class ConfigurationPage : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the page and loads data from ConfigDatabase if open.
     * @param username  Authenticated username (used for log attribution).
     * @param wrapper   Product wrapper for hardware read/write; must outlive this.
     * @param parent    Parent widget (HomeWindow).
     */
    explicit ConfigurationPage(const QString &username,
                               ProductWrapper *wrapper,
                               QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~ConfigurationPage();

protected:
    /** @brief Re-loads table data from ConfigDatabase when the page becomes visible. */
    void showEvent(QShowEvent *event) override;

private slots:
    /** @brief Saves comm port settings to settings.ini and reconfigures ports. */
    void onBtnCommApplyClicked();

    /** @brief Validates, writes hardware, saves to database. */
    void onBtnUpdateClicked();

    /** @brief Reads back from hardware and compares to last sent values. */
    void onBtnVerifyClicked();

private:
    /* ------------------------------------------------------------------ */
    /* Communication configuration                                          */
    /* ------------------------------------------------------------------ */

    /** @brief Populates comm config UI fields from settings.ini. */
    void loadCommConfig();

    /** @brief Returns the settings.ini path relative to the application directory. */
    static QString settingsPath();

    /* ------------------------------------------------------------------ */
    /* Data loading                                                         */
    /* ------------------------------------------------------------------ */

    /** @brief Clears tables and reloads from config_adc / config_dac. */
    void loadFromDatabase();

    /* ------------------------------------------------------------------ */
    /* Validation                                                           */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Validates all interlock and DAC rows.
     * @return false if any validation error found.
     */
    bool validateAll();

    /* ------------------------------------------------------------------ */
    /* Hardware operations                                                  */
    /* ------------------------------------------------------------------ */

    /** @brief Writes all interlock min/max and DAC values to hardware. */
    void executeHardwareWrite();

    /** @brief Reads back all values from hardware and compares to sent values. */
    void executeVerify();

    /* ------------------------------------------------------------------ */
    /* Database backup                                                      */
    /* ------------------------------------------------------------------ */

    /** @brief UPSERT all rows into config_interlock_limits and config_dac_runtime. */
    void saveToDatabase();

    /* ------------------------------------------------------------------ */
    /* Helpers                                                              */
    /* ------------------------------------------------------------------ */

    /** @brief Appends one line to the Configuration Status panel. */
    void appendLog(const QString &entry);

    /**
     * @brief Writes one log entry to the per-session file.
     *
     * Opens the file on first call (creating Reports/<date>/ if needed).
     */
    void writeLogEntry(const QString &line);

    /** @brief Updates the footer status label. */
    void setFooterStatus(const QString &text);

    /** @brief Converts a 4-char hex string from the DB to a U16BIT address. */
    static U16BIT hexToAddr(const QString &hex);

    /* ------------------------------------------------------------------ */
    /* Parameter cache structs                                              */
    /* ------------------------------------------------------------------ */

    struct InterlockRow {
        int     paramId;
        QString name;
        QString unit;
        double  allowMin;
        double  allowMax;
        U16BIT  minThreshAddr;
        U16BIT  maxThreshAddr;
        int     savedId;      /**< config_interlock_limits row id; -1 = not yet saved. */
        int     lastSentMin;  /**< raw U16BIT as int; -1 = not yet sent. */
        int     lastSentMax;
    };

    struct DacRow {
        int     paramId;
        QString name;
        QString unit;
        double  allowMin;
        double  allowMax;
        U16BIT  setAddr;
        int     savedId;      /**< config_dac_runtime row id; -1 = not yet saved. */
        int     lastSentVal;  /**< raw U16BIT as int; -1 = not yet sent. */
    };

    /* ------------------------------------------------------------------ */
    /* Member data                                                          */
    /* ------------------------------------------------------------------ */

    Ui::ConfigurationPage *m_ui;
    ProductWrapper        *m_wrapper;
    QString                m_username;
    bool                   m_populated;
    QString                m_logFilePath;

    QVector<InterlockRow>  m_interlockRows;
    QVector<DacRow>        m_dacRows;
};

#endif /* DP_APP_CONFIGPAGE_H */
