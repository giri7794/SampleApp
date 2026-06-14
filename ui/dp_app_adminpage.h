/**
 * @file dp_app_adminpage.h
 * @brief Administrator panel — accessible to admin role only.
 *
 * Hosts a QTabWidget with four configuration tabs (ADC, DAC,
 * Discrete Output, Discrete Input).  Opens the configuration
 * database on construction and forwards Load requests from any
 * tab to all tabs simultaneously.
 */

#ifndef DP_APP_ADMINPAGE_H
#define DP_APP_ADMINPAGE_H

#include <QWidget>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class AdminPage; }
QT_END_NAMESPACE

class AdcConfigPage;
class DacConfigPage;
class DiscreteOutPage;
class DiscreteInPage;

/**
 * @class AdminPage
 * @brief Administrator panel container with four config tabs.
 */
class AdminPage : public QWidget
{
    Q_OBJECT

public:
    /** @brief Constructs the admin panel and opens the default configuration database. */
    explicit AdminPage(const QString &username, QWidget *parent = nullptr);

    /** @brief Destructor. Closes the database connection. */
    ~AdminPage();

public slots:
    /**
     * @brief Switches the shared database to filePath and refreshes all tabs.
     *
     * Connected to sigLoadRequested from each tab page.
     */
    void onLoadRequested(const QString &filePath);

    /**
     * @brief Generates DP_APP_REGISTERS.h, .csv, and .json into ./Generated/.
     *
     * Connected to btnGenerateFiles in the footer.  Requires the database to be open.
     */
    void onGenerateFilesClicked();

private:
    /** @brief Opens filePath, creates tables, upgrades schema, saves summary, and refreshes all tab pages. */
    void openDatabase(const QString &filePath);

    /** @brief Updates the footer bar with compatibility result, schema version, and timestamp. */
    void updateFooter();

    Ui::AdminPage   *m_ui;
    AdcConfigPage   *m_adcPage;
    DacConfigPage   *m_dacPage;
    DiscreteOutPage *m_discreteOutPage;
    DiscreteInPage  *m_discreteInPage;
    QString          m_username;
};

#endif /* DP_APP_ADMINPAGE_H */
