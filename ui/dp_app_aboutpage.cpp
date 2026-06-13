/**
 * @file dp_app_aboutpage.cpp
 * @brief About page implementation.
 */

#include "dp_app_aboutpage.h"
#include "ui_dp_app_aboutpage.h"

#include "common/Checksum.h"

#include <QCoreApplication>

/* ------------------------------------------------------------------ */
/* Application constants                                               */
/* ------------------------------------------------------------------ */

static const char *const APP_COMPANY_NAME     = "Company Name";
static const char *const APP_COMPANY_ADDRESS  = "Company Address, City, Country";
static const char *const APP_COPYRIGHT        = "Copyright (c) 2026. All rights reserved.";
static const char *const APP_PRODUCT_ID       = "dp_app";
static const char *const APP_PRODUCT_VERSION  = "1.0.0";
static const char *const APP_FPGA_TYPE_ID     = "N/A";
static const char *const APP_FPGA_FW_VERSION  = "N/A";
static const char *const APP_VERSION          = "1.0.0";

/* ------------------------------------------------------------------ */
/* Helpers                                                              */
/* ------------------------------------------------------------------ */

/** Extracts the 4-digit year from the compiler-supplied __DATE__ string. */
static QString extractYear()
{
    /* __DATE__ format: "Mon DD YYYY" — year occupies the last 4 characters. */
    return QString(QLatin1String(__DATE__)).right(4);
}

/* ------------------------------------------------------------------ */
/* AboutPage                                                            */
/* ------------------------------------------------------------------ */

AboutPage::AboutPage(QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::AboutPage)
{
    m_ui->setupUi(this);
    populateFields();
}

AboutPage::~AboutPage()
{
    delete m_ui;
}

void AboutPage::populateFields()
{
    /* Company information */
    m_ui->lblCompanyName->setText(QLatin1String(APP_COMPANY_NAME));
    m_ui->lblCompanyAddress->setText(QLatin1String(APP_COMPANY_ADDRESS));
    m_ui->lblCopyright->setText(QLatin1String(APP_COPYRIGHT));
    m_ui->lblYearOfPublish->setText(extractYear());

    /* Product identifiers */
    m_ui->lblProductId->setText(QLatin1String(APP_PRODUCT_ID));
    m_ui->lblProductVersion->setText(QLatin1String(APP_PRODUCT_VERSION));

    /* FPGA information */
    m_ui->lblFpgaTypeId->setText(QLatin1String(APP_FPGA_TYPE_ID));
    m_ui->lblFpgaFirmwareVersion->setText(QLatin1String(APP_FPGA_FW_VERSION));

    /* Application version */
    m_ui->lblAppVersion->setText(QLatin1String(APP_VERSION));

    /* Application CRC32 — computed from the running executable */
    {
        const std::string appPath =
            QCoreApplication::applicationFilePath().toStdString();
        U32BIT crc = 0U;
        const S32BIT ret = computeFileCRC32(appPath.c_str(), crc);

        if (ret == ERR_SUCCESS) {
            m_ui->lblAppCRC32->setText(
                QString("0x%1").arg(static_cast<quint32>(crc),
                                    8, 16, QChar('0')).toUpper());
        } else {
            m_ui->lblAppCRC32->setText(QLatin1String("N/A"));
        }
    }

    /* Build metadata */
    m_ui->lblBuildDate->setText(QLatin1String(__DATE__));
    m_ui->lblBuildTime->setText(QLatin1String(__TIME__));
}
