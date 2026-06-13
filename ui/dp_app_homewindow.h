/**
 * @file dp_app_homewindow.h
 * @brief Home window — main application container.
 *
 * Owns all application pages via a QStackedWidget. The About page
 * is always at index 0 and is displayed immediately after login.
 * Future pages are appended to the stacked widget at construction.
 */

#ifndef DP_APP_HOMEWINDOW_H
#define DP_APP_HOMEWINDOW_H

#include <QMainWindow>

QT_BEGIN_NAMESPACE
namespace Ui { class HomeWindow; }
QT_END_NAMESPACE

class AboutPage;

/**
 * @class HomeWindow
 * @brief Main application window hosting all pages.
 *
 * Uses QStackedWidget (stkPages) to manage page navigation.
 * The About page is added as the first page (index 0) in the
 * constructor and is shown by default.
 */
class HomeWindow : public QMainWindow
{
    Q_OBJECT

public:
    /** @brief Constructs the home window and adds all initial pages. */
    explicit HomeWindow(QWidget *parent = nullptr);

    /** @brief Destructor. */
    ~HomeWindow();

private:
    Ui::HomeWindow *m_ui;
    AboutPage      *m_aboutPage;
};

#endif /* DP_APP_HOMEWINDOW_H */
