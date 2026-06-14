/**
 * @file dp_app_interlockdialog.h
 * @brief Interlock status and control dialog for an ADC parameter.
 *
 * Displays the current interlock status, measured error value, and the
 * configured minimum/maximum thresholds.  Provides Reset and Bypass controls.
 * Privileged operations require admin re-authentication when the current user
 * is not admin.
 *
 * All four status fields are read from hardware on construction and refreshed
 * after each Reset or Bypass action.
 */

#ifndef DP_APP_INTERLOCKDIALOG_H
#define DP_APP_INTERLOCKDIALOG_H

#include "common/Types.h"

#include <QDialog>
#include <QString>

class ProductWrapper;
class QLabel;
class QPushButton;

/**
 * @class InterlockDialog
 * @brief Non-blocking interlock control dialog for a single ADC parameter.
 */
class InterlockDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the interlock dialog and reads the current hardware state.
     *
     * @param paramName   Parameter name shown in the title bar.
     * @param minimum     Lower threshold from config_adc.minimum.
     * @param maximum     Upper threshold from config_adc.maximum.
     * @param resetAddr   Interlock reset register address.
     * @param resetBit    Interlock reset bit position (1-indexed).
     * @param bypassAddr  Bypass register address.
     * @param bypassBit   Bypass bit position (1-indexed).
     * @param intlkAddr   Interlock status register address.
     * @param intlkBit    Interlock status bit position (1-indexed).
     * @param errAddr     Error value register address (observed value when interlock triggered).
     * @param wrapper     Product wrapper; may be nullptr (operations log FAILURE).
     * @param username    Current authenticated username; "admin" skips AuthDialog.
     * @param parent      Parent widget.
     */
    explicit InterlockDialog(const QString &paramName,
                             double minimum, double maximum,
                             U16BIT resetAddr,  U8BIT resetBit,
                             U16BIT bypassAddr, U8BIT bypassBit,
                             U16BIT intlkAddr,  U8BIT intlkBit,
                             U16BIT errAddr,
                             ProductWrapper *wrapper,
                             const QString  &username,
                             QWidget        *parent = nullptr);

private slots:
    /** @brief Triggers a hardware interlock reset (admin-gated). */
    void onResetClicked();

    /** @brief Toggles bypass enable/disable (admin-gated). */
    void onBypassClicked();

private:
    /** @brief Reads hardware state and refreshes all four status labels. */
    void refreshStatus();

    /** @brief Shows AuthDialog for actionDescription; returns true if admin authenticates. */
    bool requireAuth(const QString &actionDescription);

    ProductWrapper *m_wrapper;
    QString         m_username;
    double          m_minimum;
    double          m_maximum;
    U16BIT          m_resetAddr;
    U8BIT           m_resetBit;
    U16BIT          m_bypassAddr;
    U8BIT           m_bypassBit;
    U16BIT          m_intlkAddr;
    U8BIT           m_intlkBit;
    U16BIT          m_errAddr;
    bool            m_bypassed;  /**< Current bypass state read from hardware. */

    QLabel      *m_lblCurrentStatus;  /**< Shows ACTIVE / CLEAR. */
    QLabel      *m_lblErrorValue;     /**< Shows measured error value or "—". */
    QLabel      *m_lblMinThreshold;   /**< Shows configured minimum threshold. */
    QLabel      *m_lblMaxThreshold;   /**< Shows configured maximum threshold. */
    QPushButton *m_btnReset;
    QPushButton *m_btnBypass;
};

#endif /* DP_APP_INTERLOCKDIALOG_H */
