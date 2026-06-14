/**
 * @file dp_app_maintenancepage.cpp
 * @brief Maintenance panel implementation.
 */

#include "dp_app_maintenancepage.h"
#include "ui_dp_app_maintenancepage.h"

#include "dp_app_mntmanualtab.h"
#include "dp_app_mnterrorlogtab.h"
#include "dp_app_mntactionlogtab.h"

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

MaintenancePage::MaintenancePage(const QString &username,
                                 ProductWrapper *wrapper,
                                 QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::MaintenancePage)
    , m_manualTab(nullptr)
    , m_errorLogTab(nullptr)
    , m_actionLogTab(nullptr)
{
    m_ui->setupUi(this);

    m_manualTab    = new MntManualTab(username, wrapper, this);
    m_errorLogTab  = new MntErrorLogTab(this);
    m_actionLogTab = new MntActionLogTab(this);

    m_ui->tabWidget->addTab(m_manualTab,
                            QLatin1String("Manual Operations"));
    m_ui->tabWidget->addTab(m_errorLogTab,
                            QLatin1String("Error Log"));
    m_ui->tabWidget->addTab(m_actionLogTab,
                            QLatin1String("Action Log"));
}

MaintenancePage::~MaintenancePage()
{
    delete m_ui;
}
