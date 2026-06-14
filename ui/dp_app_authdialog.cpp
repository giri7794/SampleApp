/**
 * @file dp_app_authdialog.cpp
 * @brief Authentication challenge dialog implementation.
 */

#include "dp_app_authdialog.h"

#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QFrame>

/* ------------------------------------------------------------------ */
/* Hardcoded credentials (mirrors LoginWindow)                         */
/* ------------------------------------------------------------------ */

namespace {

struct Credential { const char *username; const char *password; };

static const Credential s_credentials[] = {
    { "admin",     "admin"     },
    { "user",      "user"      },
    { "developer", "developer" }
};

static constexpr int CRED_COUNT =
    static_cast<int>(sizeof(s_credentials) / sizeof(s_credentials[0]));

static bool validateCredentials(const QString &username, const QString &password)
{
    for (int i = 0; i < CRED_COUNT; ++i) {
        if (username == QLatin1String(s_credentials[i].username) &&
            password == QLatin1String(s_credentials[i].password)) {
            return true;
        }
    }
    return false;
}

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* AuthDialog                                                          */
/* ------------------------------------------------------------------ */

AuthDialog::AuthDialog(const QString &actionDescription, QWidget *parent)
    : QDialog(parent)
    , m_lblAction(new QLabel(
          QString("Action: <b>%1</b>").arg(actionDescription.toHtmlEscaped()), this))
    , m_lblError(new QLabel(this))
    , m_edtUsername(new QLineEdit(this))
    , m_edtPassword(new QLineEdit(this))
    , m_btnAuthenticate(new QPushButton(QLatin1String("Authenticate"), this))
    , m_btnCancel(new QPushButton(QLatin1String("Cancel"), this))
{
    setWindowTitle(QLatin1String("Authentication Required"));
    setModal(true);
    setFixedWidth(380);

    m_edtPassword->setEchoMode(QLineEdit::Password);

    m_lblError->setStyleSheet(QLatin1String("color: red;"));
    m_lblError->setVisible(false);
    m_lblError->setWordWrap(true);

    m_edtUsername->setPlaceholderText(QLatin1String("Username"));
    m_edtPassword->setPlaceholderText(QLatin1String("Password"));

    /* Form layout */
    QFormLayout *form = new QFormLayout;
    form->addRow(QLatin1String("Username:"), m_edtUsername);
    form->addRow(QLatin1String("Password:"), m_edtPassword);

    /* Button row */
    QHBoxLayout *btnRow = new QHBoxLayout;
    btnRow->addStretch();
    btnRow->addWidget(m_btnCancel);
    btnRow->addWidget(m_btnAuthenticate);

    /* Separator */
    QFrame *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);

    /* Root layout */
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setSpacing(8);
    root->setContentsMargins(12, 12, 12, 12);
    root->addWidget(m_lblAction);
    root->addWidget(sep);
    root->addLayout(form);
    root->addWidget(m_lblError);
    root->addLayout(btnRow);

    connect(m_btnAuthenticate, &QPushButton::clicked,
            this, &AuthDialog::onAuthenticateClicked);
    connect(m_btnCancel, &QPushButton::clicked,
            this, &QDialog::reject);
    connect(m_edtPassword, &QLineEdit::returnPressed,
            this, &AuthDialog::onAuthenticateClicked);
}

void AuthDialog::onAuthenticateClicked()
{
    const QString username = m_edtUsername->text().trimmed();
    const QString password = m_edtPassword->text();

    const bool isPrivileged =
        username.compare(QLatin1String("admin"),     Qt::CaseInsensitive) == 0 ||
        username.compare(QLatin1String("developer"), Qt::CaseInsensitive) == 0;

    if (validateCredentials(username, password) && isPrivileged) {
        m_lblError->setVisible(false);
        accept();
    } else {
        m_edtPassword->clear();
        m_edtPassword->setFocus();
        m_lblError->setText(QLatin1String(
            "Authentication failed. Admin or Developer credentials required."));
        m_lblError->setVisible(true);
    }
}
