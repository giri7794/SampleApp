/**
 * @file dp_app_loginwindow.cpp
 * @brief Authentication window implementation.
 */

#include "dp_app_loginwindow.h"
#include "ui_dp_app_loginwindow.h"

#include <QApplication>

#include "module/logging/dp_wrp_loggingpro.h"

#include <string>

/* ------------------------------------------------------------------ */
/* Hardcoded credentials                                               */
/* Future: replace with config file or database lookup.                */
/* ------------------------------------------------------------------ */

namespace {

struct Credential
{
    const char *username;
    const char *password;
};

static const Credential s_credentials[] = {
    { "admin",     "admin"     },
    { "user",      "user"      },
    { "developer", "developer" }
};

static constexpr int CREDENTIAL_COUNT =
    static_cast<int>(sizeof(s_credentials) / sizeof(s_credentials[0]));

static bool validateCredentials(const QString &username, const QString &password)
{
    for (int i = 0; i < CREDENTIAL_COUNT; ++i) {
        if (username == QLatin1String(s_credentials[i].username) &&
            password == QLatin1String(s_credentials[i].password)) {
            return true;
        }
    }
    return false;
}

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* LoginWindow                                                          */
/* ------------------------------------------------------------------ */

LoginWindow::LoginWindow(QWidget *parent)
    : QDialog(parent)
    , m_ui(new Ui::LoginWindow)
{
    m_ui->setupUi(this);

    m_ui->cmbUsername->addItem(QLatin1String("admin"));
    m_ui->cmbUsername->addItem(QLatin1String("user"));
    m_ui->cmbUsername->addItem(QLatin1String("developer"));
    m_ui->cmbUsername->setCurrentIndex(0); /* default: admin */

    connect(m_ui->btnLogin,    &QPushButton::clicked,
            this, &LoginWindow::onLoginClicked);
    connect(m_ui->btnExit,     &QPushButton::clicked,
            this, &LoginWindow::onExitClicked);
    connect(m_ui->edtPassword, &QLineEdit::returnPressed,
            this, &LoginWindow::onLoginClicked);
}

LoginWindow::~LoginWindow()
{
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Private slots                                                        */
/* ------------------------------------------------------------------ */

void LoginWindow::onLoginClicked()
{
    const QString username = m_ui->cmbUsername->currentText();
    const QString password = m_ui->edtPassword->text();

    const std::string un = username.toStdString();

    if (validateCredentials(username, password)) {
        m_ui->lblError->setVisible(false);
        LogAction(un.c_str(), "Authentication", "Login", "SUCCESS");
        emit sigLoginSucceeded(username);
    } else {
        m_ui->edtPassword->clear();
        m_ui->edtPassword->setFocus();
        m_ui->lblError->setText(QLatin1String("Authentication failed. Invalid credentials."));
        m_ui->lblError->setVisible(true);
        LogAction(un.c_str(), "Authentication", "Login", "FAILURE");
    }
}

void LoginWindow::onExitClicked()
{
    QApplication::quit();
}
