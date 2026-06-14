/**
 * @file dp_app_authdialog.h
 * @brief Modal authentication challenge dialog.
 *
 * Shown before privileged actions when the current user is not admin.
 * Validates username and password against the same hardcoded credential
 * table used by LoginWindow.  Only admin credentials are accepted.
 *
 * On success: exec() returns QDialog::Accepted.
 * On cancel or failure: exec() returns QDialog::Rejected.
 */

#ifndef DP_APP_AUTHDIALOG_H
#define DP_APP_AUTHDIALOG_H

#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;

/**
 * @class AuthDialog
 * @brief Re-authentication challenge dialog for privileged operations.
 *
 * Built entirely in code; no .ui file.  Accepts only the admin
 * username / password pair.
 */
class AuthDialog : public QDialog
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the dialog.
     * @param actionDescription  Short sentence shown to the user
     *                           (e.g. "Write PRESSURE DAC register").
     * @param parent             Parent widget.
     */
    explicit AuthDialog(const QString &actionDescription, QWidget *parent = nullptr);

private slots:
    /** @brief Validates credentials; accepts or shows inline error. */
    void onAuthenticateClicked();

private:
    QLabel      *m_lblAction;
    QLabel      *m_lblError;
    QLineEdit   *m_edtUsername;
    QLineEdit   *m_edtPassword;
    QPushButton *m_btnAuthenticate;
    QPushButton *m_btnCancel;
};

#endif /* DP_APP_AUTHDIALOG_H */
