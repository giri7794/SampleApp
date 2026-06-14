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
#include "module/configdb/dp_app_regfilegenerator.h"

#include "module/logging/dp_wrp_loggingpro.h"

#include <QCoreApplication>
#include <QMessageBox>
#include <QSettings>
#include <string>

AdminPage::AdminPage(const QString &username, QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::AdminPage)
    , m_adcPage(new AdcConfigPage(username, this))
    , m_dacPage(new DacConfigPage(username, this))
    , m_discreteOutPage(new DiscreteOutPage(username, this))
    , m_discreteInPage(new DiscreteInPage(username, this))
    , m_username(username)
{
    m_ui->setupUi(this);

    m_ui->tabWidget->addTab(m_adcPage,         QLatin1String("ADC Configuration"));
    m_ui->tabWidget->addTab(m_dacPage,         QLatin1String("DAC Configuration"));
    m_ui->tabWidget->addTab(m_discreteOutPage, QLatin1String("Discrete Output Configuration"));
    m_ui->tabWidget->addTab(m_discreteInPage,  QLatin1String("Discrete Input Configuration"));

    /* Generate Register Files button. */
    connect(m_ui->btnGenerateFiles, &QPushButton::clicked,
            this, &AdminPage::onGenerateFilesClicked);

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
    delete m_ui;        /* Destroys child tab pages + their QSqlTableModel members first. */
    ConfigDatabase::close();
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void AdminPage::openDatabase(const QString &filePath)
{
    const QString appDir = QCoreApplication::applicationDirPath();

    if (ConfigDatabase::open(filePath) != ERR_SUCCESS) {
        LogError("Database", "AdminPage::openDatabase", ERR_FAILURE);
        QMessageBox::warning(this, QLatin1String("Database Error"),
            QString("Cannot open configuration file:\n%1").arg(filePath));
        return;
    }

    ConfigDatabase::createTables();
    ConfigDatabase::upgradeSchema(appDir);
    ConfigDatabase::saveSummary(appDir);

    m_adcPage->refreshFromDatabase();
    m_dacPage->refreshFromDatabase();
    m_discreteOutPage->refreshFromDatabase();
    m_discreteInPage->refreshFromDatabase();

    updateFooter();
}

void AdminPage::updateFooter()
{
    const QString appDir = QCoreApplication::applicationDirPath();

    /* Compatibility result */
    const S32BIT result = ConfigDatabase::checkCompatibility(appDir);
    if (result == ERR_SUCCESS) {
        m_ui->lblCompatibilityValue->setText(QLatin1String("SUCCESS"));
        m_ui->lblCompatibilityValue->setStyleSheet(
            QLatin1String("color: green; font-weight: bold;"));
    } else {
        m_ui->lblCompatibilityValue->setText(QLatin1String("FAILURE"));
        m_ui->lblCompatibilityValue->setStyleSheet(
            QLatin1String("color: red; font-weight: bold;"));
    }

    /* Schema version from settings.ini */
    QSettings cfg(appDir + QLatin1String("/settings.ini"), QSettings::IniFormat);
    const QString schemaVer = cfg.value(QLatin1String("db_schema_version"),
                                        QLatin1String(ConfigDatabase::CURRENT_SCHEMA_VERSION))
                                 .toString();
    m_ui->lblSchemaVersionValue->setText(schemaVer);

    /* Timestamp from config_summary */
    const QString ts = ConfigDatabase::summaryTimestamp();
    m_ui->lblConfigInfoValue->setText(ts.isEmpty() ? QLatin1String("-") : ts);
}

/* ------------------------------------------------------------------ */
/* Public slots                                                        */
/* ------------------------------------------------------------------ */

void AdminPage::onGenerateFilesClicked()
{
    if (!ConfigDatabase::isOpen()) {
        QMessageBox::warning(this, QLatin1String("Generate Register Files"),
                             QLatin1String("No configuration database is open."));
        return;
    }

    const QString appDir    = QCoreApplication::applicationDirPath();
    const QString outputDir = appDir + QLatin1String("/Generated");

    QSettings cfg(appDir + QLatin1String("/settings.ini"), QSettings::IniFormat);
    const QString productId = cfg.value(QLatin1String("product_id"),
                                        QLatin1String("dp_app")).toString();

    const S32BIT rc = RegisterFileGenerator::generate(outputDir, productId);
    const std::string un = m_username.toStdString();

    if (rc == ERR_SUCCESS) {
        LogAction(un.c_str(), "Administrator", "Generate Register Files", "SUCCESS");
        QMessageBox::information(
            this,
            QLatin1String("Generate Register Files"),
            QString("Register files written to:\n%1").arg(outputDir));
    } else {
        LogError("Administrator", "onGenerateFilesClicked", rc);
        QMessageBox::warning(
            this,
            QLatin1String("Generate Register Files"),
            QString("Failed to generate register files.\nOutput directory: %1").arg(outputDir));
    }
}

void AdminPage::onLoadRequested(const QString &filePath)
{
    m_adcPage->detachDatabase();
    m_dacPage->detachDatabase();
    m_discreteOutPage->detachDatabase();
    m_discreteInPage->detachDatabase();
    ConfigDatabase::close();
    openDatabase(filePath);
    const std::string un = m_username.toStdString();
    const char * const status = ConfigDatabase::isOpen() ? "SUCCESS" : "FAILURE";
    LogAction(un.c_str(), "Administrator", "Load Configuration", status);
}
