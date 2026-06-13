/**
 * @file dp_app_homewindow.h
 * @brief Home window — main application shell with navigation framework.
 *
 * Hosts a header bar (menu toggle + page title), a collapsible sidebar
 * (QListWidget), a QStackedWidget content area, and a footer bar
 * (date/time/elapsed/user). Navigation selection drives the stacked widget.
 */

#ifndef DP_APP_HOMEWINDOW_H
#define DP_APP_HOMEWINDOW_H

#include <QMainWindow>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui { class HomeWindow; }
QT_END_NAMESPACE

class AboutPage;
class QTimer;

/**
 * @class HomeWindow
 * @brief Main application window with sidebar navigation and paged content.
 *
 * Pages (QStackedWidget indices):
 *   0 — Configuration (placeholder)
 *   1 — Display       (placeholder)
 *   2 — Debug         (placeholder)
 *   3 — About         (AboutPage instance)
 *
 * Default page is About (index 3).
 */
class HomeWindow : public QMainWindow
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the home window.
     * @param username  Authenticated username displayed in the footer.
     * @param parent    Optional parent widget.
     */
    explicit HomeWindow(const QString &username, QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~HomeWindow();

private slots:
    /** @brief Toggles sidebar between expanded (160 px) and folded (48 px). */
    void onMenuClicked();

    /** @brief Switches the content page and updates the page header title. */
    void onPageChanged(int index);

    /** @brief Updates footer date, time, and application elapsed time (1 s cadence). */
    void onTimerTick();

private:
    /** @brief Populates lstNavigation with icons and labels. */
    void setupNavigation();

    Ui::HomeWindow *m_ui;
    AboutPage      *m_aboutPage;
    QTimer         *m_timer;
    QString         m_username;
    int             m_elapsedSeconds;
    bool            m_sidebarExpanded;

    static const int SIDEBAR_EXPANDED_WIDTH = 160;
    static const int SIDEBAR_FOLDED_WIDTH   = 48;
};

#endif /* DP_APP_HOMEWINDOW_H */
