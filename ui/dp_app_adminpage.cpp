/**
 * @file dp_app_adminpage.cpp
 * @brief Administrator panel implementation.
 */

#include "dp_app_adminpage.h"
#include "ui_dp_app_adminpage.h"

#include "dp_app_adcconfig.h"
#include "dp_app_dacconfig.h"
#include "dp_app_discreteout.h"
#include "dp_app_discretein.h"
#include "module/configdb/dp_app_configdb.h"

#include <QCoreApplication>
#include <QMessageBox>

AdminPage::AdminPage(QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::AdminPage)
    , m_adcPage(new AdcConfigPage(this))
    , m_dacPage(new DacConfigPage(this))
    , m_discreteOutPage(new DiscreteOutPage(this))
    , m_discreteInPage(new DiscreteInPage(this))
{
    m_ui->setupUi(this);

    m_ui->tabWidget->addTab(m_adcPage,         QLatin1String("ADC Configuration"));
    m_ui->tabWidget->addTab(m_dacPage,         QLatin1String("DAC Configuration"));
    m_ui->tabWidget->addTab(m_discreteOutPage, QLatin1String("Discrete Output Configuration"));
    m_ui->tabWidget->addTab(m_discreteInPage,  QLatin1String("Discrete Input Configuration"));

    /* Forward Load requests from any tab to all tabs. */
    connect(m_adcPage,         &AdcConfigPage::sigLoadRequested,
            this, &AdminPage::onLoadRequested);
    connect(m_dacPage,         &DacConfigPage::sigLoadRequested,
            this, &AdminPage::onLoadRequested);
    connect(m_discreteOutPage, &DiscreteOutPage::sigLoadRequested,
            this, &AdminPage::onLoadRequested);
    connect(m_discreteInPage,  &DiscreteInPage::sigLoadRequested,
            this, &AdminPage::onLoadRequested);

    /* Open the database constructed from settings.ini. */
    const QString appDir = QCoreApplication::applicationDirPath();
    openDatabase(ConfigDatabase::buildFilePath(appDir));
}

AdminPage::~AdminPage()
{
    ConfigDatabase::close();
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void AdminPage::openDatabase(const QString &filePath)
{
    if (ConfigDatabase::open(filePath) != ERR_SUCCESS) {
        QMessageBox::warning(this, QLatin1String("Database Error"),
            QString("Cannot open configuration file:\n%1").arg(filePath));
        return;
    }
    ConfigDatabase::createTables();

    m_adcPage->refreshFromDatabase();
    m_dacPage->refreshFromDatabase();
    m_discreteOutPage->refreshFromDatabase();
    m_discreteInPage->refreshFromDatabase();
}

/* ------------------------------------------------------------------ */
/* Public slots                                                        */
/* ------------------------------------------------------------------ */

void AdminPage::onLoadRequested(const QString &filePath)
{
    ConfigDatabase::close();
    openDatabase(filePath);
}
