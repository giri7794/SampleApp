/**
 * @file dp_app_loginwindow.h
 * @brief Authentication window.
 *
 * First window shown at application startup. Presents username
 * selection and a masked password field. Emits sigLoginSucceeded()
 * on successful authentication.
 */

#ifndef DP_APP_LOGINWINDOW_H
#define DP_APP_LOGINWINDOW_H

#include <QDialog>

QT_BEGIN_NAMESPACE
namespace Ui { class LoginWindow; }
QT_END_NAMESPACE

/**
 * @class LoginWindow
 * @brief Modal-style authentication dialog.
 *
 * Validates credentials against a hardcoded set.
 * Emits sigLoginSucceeded() on success; displays an inline
 * error message on failure. Exit button terminates the application.
 */
class LoginWindow : public QDialog
{
    Q_OBJECT

public:
    /** @brief Constructs the login window. */
    explicit LoginWindow(QWidget *parent = nullptr);

    /** @brief Destructor. Releases the generated UI. */
    ~LoginWindow();

signals:
    /** @brief Emitted after credentials are validated successfully. Carries the authenticated username. */
    void sigLoginSucceeded(const QString &username);

private slots:
    /** @brief Validates credentials and emits sigLoginSucceeded or shows error. */
    void onLoginClicked();

    /** @brief Terminates the application. */
    void onExitClicked();

private:
    Ui::LoginWindow *m_ui;
};

#endif /* DP_APP_LOGINWINDOW_H */
