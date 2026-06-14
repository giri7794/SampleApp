/**
 * @file dp_app_homewindow.h
 * @brief Home window — main application shell with navigation framework.
 *
 * Header: hamburger toggle + static product name (center-aligned).
 * Sidebar: collapsible QListWidget; entries filtered by role (USER/ADMIN/DEVELOPER).
 * Content: QStackedWidget — Administrator(0), Home(1), Configuration(2),
 *          Maintenance(3), About(4).
 * Footer: live date / time / elapsed / logged-in user.
 *
 * Role levels: USER=0 (Home, About), ADMIN=1 (+Configuration, +Maintenance),
 *              DEVELOPER=2 (+Administrator).
 */

#ifndef DP_APP_HOMEWINDOW_H
#define DP_APP_HOMEWINDOW_H

#include <QMainWindow>
#include <QString>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class HomeWindow; }
QT_END_NAMESPACE

class AboutPage;
class AdminPage;
class ConfigurationPage;
class HomePage;
class MaintenancePage;
class ProductWrapper;
class QTimer;
class QCloseEvent;

/**
 * @class HomeWindow
 * @brief Main application window with role-aware sidebar navigation.
 *
 * Navigation entries and their stkPages indices:
 *   0 — Administrator (admin only)
 *   1 — Home
 *   2 — Configuration
 *   3 — Maintenance
 *   4 — About  (AboutPage, added in constructor)
 *
 * Default page: About.
 */
class HomeWindow : public QMainWindow
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the home window.
     * @param username  Authenticated username; drives role-based nav and footer label.
     * @param parent    Optional parent widget.
     */
    explicit HomeWindow(const QString &username, QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~HomeWindow();

protected:
    /** @brief Logs logout and allows the close event to proceed. */
    void closeEvent(QCloseEvent *event) override;

private slots:
    /** @brief Toggles sidebar between expanded (160 px) and folded (48 px). */
    void onMenuClicked();

    /** @brief Switches content page when nav selection changes. */
    void onPageChanged(int row);

    /** @brief Updates footer date, time, and elapsed time (1 s cadence). */
    void onTimerTick();

private:
    /** @brief Populates lstNavigation; skips entries whose minRole exceeds the current user's role. */
    void setupNavigation();

    static const int MAX_NAV_ENTRIES    = 5;
    static const int SIDEBAR_EXPANDED_WIDTH = 160;
    static const int SIDEBAR_FOLDED_WIDTH   = 48;

    Ui::HomeWindow                *m_ui;
    AboutPage                     *m_aboutPage;
    QTimer                        *m_timer;
    QString                        m_username;
    int                            m_elapsedSeconds;
    bool                           m_sidebarExpanded;
    std::unique_ptr<ProductWrapper> m_comm; /**< Shared hardware layer passed to pages. */

    int m_navPageMap[MAX_NAV_ENTRIES];   /**< nav list row  → stkPages index      */
    int m_navEntryMap[MAX_NAV_ENTRIES];  /**< nav list row  → NAV_ENTRIES[] index */
    int m_navCount;                      /**< active entries in lstNavigation      */
};

#endif /* DP_APP_HOMEWINDOW_H */
