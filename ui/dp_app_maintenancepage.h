/**
 * @file dp_app_maintenancepage.h
 * @brief Maintenance panel — accessible to admin role only.
 *
 * Hosts a QTabWidget with three tabs:
 *   Tab 0: Manual Operations (MntManualTab)
 *   Tab 1: Error Log         (MntErrorLogTab)
 *   Tab 2: Action Log        (MntActionLogTab)
 *
 * Access control is enforced at the navigation level in HomeWindow
 * (Maintenance entry is adminOnly=true).
 */

#ifndef DP_APP_MAINTENANCEPAGE_H
#define DP_APP_MAINTENANCEPAGE_H

#include <QWidget>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class MaintenancePage; }
QT_END_NAMESPACE

class ProductWrapper;
class MntManualTab;
class MntErrorLogTab;
class MntActionLogTab;

/**
 * @class MaintenancePage
 * @brief Maintenance panel container with three operational tabs.
 */
class MaintenancePage : public QWidget
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the maintenance panel and its three tabs.
     * @param username  Authenticated username passed to the Manual Operations tab.
     * @param comm      Hardware communication layer passed to the Manual Operations tab.
     * @param parent    Parent widget.
     */
    explicit MaintenancePage(const QString &username,
                             ProductWrapper *wrapper,
                             QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~MaintenancePage();

private:
    Ui::MaintenancePage *m_ui;
    MntManualTab        *m_manualTab;
    MntErrorLogTab      *m_errorLogTab;
    MntActionLogTab     *m_actionLogTab;
};

#endif /* DP_APP_MAINTENANCEPAGE_H */
