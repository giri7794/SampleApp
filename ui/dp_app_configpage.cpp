/**
 * @file dp_app_configpage.cpp
 * @brief Configuration page implementation.
 */

#include "dp_app_configpage.h"
#include "ui_dp_app_configpage.h"

#include "module/configdb/dp_app_configdb.h"
#include "module/communication/dp_wrp_productpro.h"
#include "module/logging/dp_wrp_loggingpro.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QHeaderView>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QSpinBox>
#include <QLabel>
#include <QDateTime>
#include <QDate>
#include <QTime>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QMessageBox>
#include <QShowEvent>
#include <QCoreApplication>
#include <QSettings>
#include <QLineEdit>
#include <QComboBox>

#include <string>

/* ------------------------------------------------------------------ */
/* Column indices                                                       */
/* ------------------------------------------------------------------ */

namespace {

/* Interlock table columns (6 columns — Status removed per spec) */
static constexpr int IL_COL_PARAM    = 0;
static constexpr int IL_COL_UNIT     = 1;
static constexpr int IL_COL_ALLMIN   = 2;
static constexpr int IL_COL_ALLMAX   = 3;
static constexpr int IL_COL_USERMIN  = 4;
static constexpr int IL_COL_USERMAX  = 5;

/* Interlock column fixed widths (px) */
static constexpr int IL_W_PARAM    = 180;
static constexpr int IL_W_UNIT     = 80;
static constexpr int IL_W_ALLMIN   = 120;
static constexpr int IL_W_ALLMAX   = 120;
static constexpr int IL_W_USERMIN  = 120;
static constexpr int IL_W_USERMAX  = 120;

/* DAC table columns (5 columns — Status removed per spec) */
static constexpr int DAC_COL_PARAM   = 0;
static constexpr int DAC_COL_UNIT    = 1;
static constexpr int DAC_COL_ALLMIN  = 2;
static constexpr int DAC_COL_ALLMAX  = 3;
static constexpr int DAC_COL_USERVAL = 4;

/* DAC column fixed widths (px) */
static constexpr int DAC_W_PARAM    = 180;
static constexpr int DAC_W_UNIT     = 80;
static constexpr int DAC_W_ALLMIN   = 120;
static constexpr int DAC_W_ALLMAX   = 120;
static constexpr int DAC_W_USERVAL  = 120;

static constexpr int SPINBOX_RAW_MIN = 0;
static constexpr int SPINBOX_RAW_MAX = 65535; /* U16BIT range */

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

ConfigurationPage::ConfigurationPage(const QString &username,
                                     ProductWrapper *wrapper,
                                     QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::ConfigurationPage)
    , m_wrapper(wrapper)
    , m_username(username)
    , m_populated(false)
{
    m_ui->setupUi(this);

    /* Interlock table — fixed column widths, no stretch, center-align values. */
    QHeaderView *ilH = m_ui->tblInterlockLimits->horizontalHeader();
    ilH->setSectionResizeMode(QHeaderView::Fixed);
    ilH->setStretchLastSection(false);
    m_ui->tblInterlockLimits->setColumnWidth(IL_COL_PARAM,   IL_W_PARAM);
    m_ui->tblInterlockLimits->setColumnWidth(IL_COL_UNIT,    IL_W_UNIT);
    m_ui->tblInterlockLimits->setColumnWidth(IL_COL_ALLMIN,  IL_W_ALLMIN);
    m_ui->tblInterlockLimits->setColumnWidth(IL_COL_ALLMAX,  IL_W_ALLMAX);
    m_ui->tblInterlockLimits->setColumnWidth(IL_COL_USERMIN, IL_W_USERMIN);
    m_ui->tblInterlockLimits->setColumnWidth(IL_COL_USERMAX, IL_W_USERMAX);
    m_ui->tblInterlockLimits->verticalHeader()->setDefaultSectionSize(26);
    m_ui->tblInterlockLimits->verticalHeader()->setVisible(false);

    /* DAC table — fixed column widths, no stretch. */
    QHeaderView *dacH = m_ui->tblDacConfig->horizontalHeader();
    dacH->setSectionResizeMode(QHeaderView::Fixed);
    dacH->setStretchLastSection(false);
    m_ui->tblDacConfig->setColumnWidth(DAC_COL_PARAM,   DAC_W_PARAM);
    m_ui->tblDacConfig->setColumnWidth(DAC_COL_UNIT,    DAC_W_UNIT);
    m_ui->tblDacConfig->setColumnWidth(DAC_COL_ALLMIN,  DAC_W_ALLMIN);
    m_ui->tblDacConfig->setColumnWidth(DAC_COL_ALLMAX,  DAC_W_ALLMAX);
    m_ui->tblDacConfig->setColumnWidth(DAC_COL_USERVAL, DAC_W_USERVAL);
    m_ui->tblDacConfig->verticalHeader()->setDefaultSectionSize(26);
    m_ui->tblDacConfig->verticalHeader()->setVisible(false);

    /* Splitter initial sizes: ~60% tab widget, ~40% status panel. */
    m_ui->splitterMain->setSizes({ 360, 200 });

    connect(m_ui->btnCommApply, &QPushButton::clicked,
            this, &ConfigurationPage::onBtnCommApplyClicked);
    connect(m_ui->btnUpdate, &QPushButton::clicked,
            this, &ConfigurationPage::onBtnUpdateClicked);
    connect(m_ui->btnVerify, &QPushButton::clicked,
            this, &ConfigurationPage::onBtnVerifyClicked);

    /* Load comm config defaults from settings.ini. */
    loadCommConfig();
}

ConfigurationPage::~ConfigurationPage()
{
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Qt overrides                                                        */
/* ------------------------------------------------------------------ */

void ConfigurationPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (!m_populated && ConfigDatabase::isOpen()) {
        loadFromDatabase();
    }
}

/* ------------------------------------------------------------------ */
/* Communication configuration                                         */
/* ------------------------------------------------------------------ */

QString ConfigurationPage::settingsPath()
{
    return QCoreApplication::applicationDirPath() + QLatin1String("/settings.ini");
}

/** Maps a baud-rate string to the matching QComboBox index (returns 4 = 115200 as default). */
static int baudIndex(const QString &baud)
{
    static const char *const BAUDS[] = {"9600","19200","38400","57600","115200","230400"};
    for (int i = 0; i < 6; ++i) {
        if (baud == QLatin1String(BAUDS[i])) { return i; }
    }
    return 4; /* 115200 */
}

void ConfigurationPage::loadCommConfig()
{
    QSettings ini(settingsPath(), QSettings::IniFormat);

    /* Config port */
    m_ui->edtConfigPortName->setText(
        ini.value(QLatin1String("CommPort/config_port_name"), QLatin1String("COM1")).toString());
    m_ui->cmbConfigBaud->setCurrentIndex(
        baudIndex(ini.value(QLatin1String("CommPort/config_port_baud"),
                            QLatin1String("115200")).toString()));
    m_ui->cmbConfigDataBits->setCurrentIndex(
        ini.value(QLatin1String("CommPort/config_port_databits"), 8).toInt() == 7 ? 1 : 0);
    m_ui->cmbConfigStopBits->setCurrentIndex(
        ini.value(QLatin1String("CommPort/config_port_stopbits"), 1).toInt() == 2 ? 1 : 0);
    {
        const QString par =
            ini.value(QLatin1String("CommPort/config_port_parity"),
                      QLatin1String("none")).toString().toLower();
        m_ui->cmbConfigParity->setCurrentIndex(
            par == QLatin1String("even") ? 1 : par == QLatin1String("odd") ? 2 : 0);
    }

    /* Health port */
    m_ui->edtHealthPortName->setText(
        ini.value(QLatin1String("CommPort/health_port_name"), QLatin1String("COM2")).toString());
    m_ui->cmbHealthBaud->setCurrentIndex(
        baudIndex(ini.value(QLatin1String("CommPort/health_port_baud"),
                            QLatin1String("115200")).toString()));
    m_ui->cmbHealthDataBits->setCurrentIndex(
        ini.value(QLatin1String("CommPort/health_port_databits"), 8).toInt() == 7 ? 1 : 0);
    m_ui->cmbHealthStopBits->setCurrentIndex(
        ini.value(QLatin1String("CommPort/health_port_stopbits"), 1).toInt() == 2 ? 1 : 0);
    {
        const QString par =
            ini.value(QLatin1String("CommPort/health_port_parity"),
                      QLatin1String("none")).toString().toLower();
        m_ui->cmbHealthParity->setCurrentIndex(
            par == QLatin1String("even") ? 1 : par == QLatin1String("odd") ? 2 : 0);
    }
}

void ConfigurationPage::onBtnCommApplyClicked()
{
    const QString cfgPort    = m_ui->edtConfigPortName->text().trimmed();
    const QString healthPort = m_ui->edtHealthPortName->text().trimmed();

    if (cfgPort.isEmpty() || healthPort.isEmpty()) {
        appendLog(QLatin1String("Error: port name cannot be empty."));
        return;
    }

    /* Map combo selections to SerialPort::Config field values */
    static const U32BIT BAUD_VALUES[] = {9600U,19200U,38400U,57600U,115200U,230400U};

    SerialPort::Config cfgSettings;
    cfgSettings.baudRate    = BAUD_VALUES[m_ui->cmbConfigBaud->currentIndex()];
    cfgSettings.dataBits    = (m_ui->cmbConfigDataBits->currentIndex() == 1) ? 7U : 8U;
    cfgSettings.stopBits    = (m_ui->cmbConfigStopBits->currentIndex() == 1)
                              ? SerialPort::StopBits::Two : SerialPort::StopBits::One;
    cfgSettings.flowControl = SerialPort::FlowControl::None;
    switch (m_ui->cmbConfigParity->currentIndex()) {
        case 1:  cfgSettings.parity = SerialPort::Parity::Even; break;
        case 2:  cfgSettings.parity = SerialPort::Parity::Odd;  break;
        default: cfgSettings.parity = SerialPort::Parity::None; break;
    }

    SerialPort::Config healthSettings;
    healthSettings.baudRate    = BAUD_VALUES[m_ui->cmbHealthBaud->currentIndex()];
    healthSettings.dataBits    = (m_ui->cmbHealthDataBits->currentIndex() == 1) ? 7U : 8U;
    healthSettings.stopBits    = (m_ui->cmbHealthStopBits->currentIndex() == 1)
                                 ? SerialPort::StopBits::Two : SerialPort::StopBits::One;
    healthSettings.flowControl = SerialPort::FlowControl::None;
    switch (m_ui->cmbHealthParity->currentIndex()) {
        case 1:  healthSettings.parity = SerialPort::Parity::Even; break;
        case 2:  healthSettings.parity = SerialPort::Parity::Odd;  break;
        default: healthSettings.parity = SerialPort::Parity::None; break;
    }

    /* Apply to ProductWrapper */
    m_wrapper->configurePort(false, cfgSettings);
    m_wrapper->configurePort(true,  healthSettings);
    m_wrapper->closeConfigPort();
    m_wrapper->closeHealthPort();
    const S32BIT cfgOpenRc    = m_wrapper->openConfigPort(cfgPort.toStdString());
    const S32BIT healthOpenRc = m_wrapper->openHealthPort(healthPort.toStdString());

    /* Persist to settings.ini */
    QSettings ini(settingsPath(), QSettings::IniFormat);
    ini.setValue(QLatin1String("CommPort/config_port_name"),     cfgPort);
    ini.setValue(QLatin1String("CommPort/config_port_baud"),
                 QString::number(cfgSettings.baudRate));
    ini.setValue(QLatin1String("CommPort/config_port_databits"),
                 static_cast<int>(cfgSettings.dataBits));
    ini.setValue(QLatin1String("CommPort/config_port_stopbits"),
                 (cfgSettings.stopBits == SerialPort::StopBits::Two) ? 2 : 1);
    ini.setValue(QLatin1String("CommPort/config_port_parity"),
                 m_ui->cmbConfigParity->currentText().toLower());

    ini.setValue(QLatin1String("CommPort/health_port_name"),     healthPort);
    ini.setValue(QLatin1String("CommPort/health_port_baud"),
                 QString::number(healthSettings.baudRate));
    ini.setValue(QLatin1String("CommPort/health_port_databits"),
                 static_cast<int>(healthSettings.dataBits));
    ini.setValue(QLatin1String("CommPort/health_port_stopbits"),
                 (healthSettings.stopBits == SerialPort::StopBits::Two) ? 2 : 1);
    ini.setValue(QLatin1String("CommPort/health_port_parity"),
                 m_ui->cmbHealthParity->currentText().toLower());
    ini.sync();

    appendLog(QString("Config port  %1 @ %2 baud  —  %3")
                  .arg(cfgPort)
                  .arg(cfgSettings.baudRate)
                  .arg(cfgOpenRc == 0 ? QLatin1String("OPEN OK") : QLatin1String("OPEN FAILED")));
    appendLog(QString("Health port  %1 @ %2 baud  —  %3")
                  .arg(healthPort)
                  .arg(healthSettings.baudRate)
                  .arg(healthOpenRc == 0 ? QLatin1String("OPEN OK") : QLatin1String("OPEN FAILED")));
    setFooterStatus(QLatin1String("Communication settings applied."));
    const std::string un = m_username.toStdString();
    LogAction(un.c_str(), "CommConfig", "Apply", "SUCCESS");
}

/* ------------------------------------------------------------------ */
/* Data loading                                                        */
/* ------------------------------------------------------------------ */

void ConfigurationPage::loadFromDatabase()
{
    if (!ConfigDatabase::isOpen()) { return; }

    m_interlockRows.clear();
    m_dacRows.clear();
    m_ui->tblInterlockLimits->setRowCount(0);
    m_ui->tblDacConfig->setRowCount(0);

    const QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));

    /* -- Interlock Limits: populated from config_adc -- */
    QSqlQuery q(db);
    q.exec(QLatin1String(
        "SELECT parameter_id, parameter_name, unit, minimum, maximum, "
        "min_threshold_reg_addr, max_threshold_reg_addr "
        "FROM config_adc ORDER BY sequence_no"));

    while (q.next()) {
        InterlockRow row;
        row.paramId       = q.value(0).toInt();
        row.name          = q.value(1).toString();
        row.unit          = q.value(2).toString();
        row.allowMin      = q.value(3).toDouble();
        row.allowMax      = q.value(4).toDouble();
        row.minThreshAddr = hexToAddr(q.value(5).toString());
        row.maxThreshAddr = hexToAddr(q.value(6).toString());
        row.savedId       = -1;
        row.lastSentMin   = -1;
        row.lastSentMax   = -1;

        /* Restore previously saved runtime row if present. */
        QSqlQuery qs(db);
        qs.prepare(QLatin1String(
            "SELECT parameter_id, user_min, user_max "
            "FROM config_interlock_limits WHERE parameter_name=? LIMIT 1"));
        qs.addBindValue(row.name);
        if (qs.exec() && qs.next()) {
            row.savedId     = qs.value(0).toInt();
            row.lastSentMin = static_cast<int>(qs.value(1).toDouble());
            row.lastSentMax = static_cast<int>(qs.value(2).toDouble());
        }

        const int r = m_interlockRows.size();
        m_interlockRows.append(row);

        m_ui->tblInterlockLimits->insertRow(r);

        /* Parameter Name — left-aligned. */
        auto *itmParam = new QTableWidgetItem(row.name);
        itmParam->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_ui->tblInterlockLimits->setItem(r, IL_COL_PARAM, itmParam);

        /* Unit, Allow Min/Max — center-aligned. */
        auto *itmUnit   = new QTableWidgetItem(row.unit);
        auto *itmAllMin = new QTableWidgetItem(QString::number(row.allowMin, 'f', 2));
        auto *itmAllMax = new QTableWidgetItem(QString::number(row.allowMax, 'f', 2));
        itmUnit->setTextAlignment(Qt::AlignCenter);
        itmAllMin->setTextAlignment(Qt::AlignCenter);
        itmAllMax->setTextAlignment(Qt::AlignCenter);
        m_ui->tblInterlockLimits->setItem(r, IL_COL_UNIT,   itmUnit);
        m_ui->tblInterlockLimits->setItem(r, IL_COL_ALLMIN, itmAllMin);
        m_ui->tblInterlockLimits->setItem(r, IL_COL_ALLMAX, itmAllMax);

        /* User Min spinbox. */
        QSpinBox *spbMin = new QSpinBox;
        spbMin->setRange(SPINBOX_RAW_MIN, SPINBOX_RAW_MAX);
        spbMin->setValue(row.lastSentMin >= 0 ? row.lastSentMin : 0);
        spbMin->setAlignment(Qt::AlignCenter);
        m_ui->tblInterlockLimits->setCellWidget(r, IL_COL_USERMIN, spbMin);

        /* User Max spinbox. */
        QSpinBox *spbMax = new QSpinBox;
        spbMax->setRange(SPINBOX_RAW_MIN, SPINBOX_RAW_MAX);
        spbMax->setValue(row.lastSentMax >= 0 ? row.lastSentMax : 0);
        spbMax->setAlignment(Qt::AlignCenter);
        m_ui->tblInterlockLimits->setCellWidget(r, IL_COL_USERMAX, spbMax);
    }

    /* -- DAC Configuration: query config_dac -- */
    q.exec(QLatin1String(
        "SELECT parameter_id, parameter_name, unit, minimum, maximum, set_value_reg_addr "
        "FROM config_dac ORDER BY sequence_no"));

    while (q.next()) {
        DacRow row;
        row.paramId     = q.value(0).toInt();
        row.name        = q.value(1).toString();
        row.unit        = q.value(2).toString();
        row.allowMin    = q.value(3).toDouble();
        row.allowMax    = q.value(4).toDouble();
        row.setAddr     = hexToAddr(q.value(5).toString());
        row.savedId     = -1;
        row.lastSentVal = -1;

        /* Restore previously saved runtime row if present. */
        QSqlQuery qs(db);
        qs.prepare(QLatin1String(
            "SELECT parameter_id, user_value "
            "FROM config_dac_runtime WHERE parameter_name=? LIMIT 1"));
        qs.addBindValue(row.name);
        if (qs.exec() && qs.next()) {
            row.savedId     = qs.value(0).toInt();
            row.lastSentVal = static_cast<int>(qs.value(1).toDouble());
        }

        const int r = m_dacRows.size();
        m_dacRows.append(row);

        m_ui->tblDacConfig->insertRow(r);

        /* Parameter Name — left-aligned. */
        auto *itmParam = new QTableWidgetItem(row.name);
        itmParam->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_ui->tblDacConfig->setItem(r, DAC_COL_PARAM, itmParam);

        /* Unit, Allow Min/Max — center-aligned. */
        auto *itmUnit   = new QTableWidgetItem(row.unit);
        auto *itmAllMin = new QTableWidgetItem(QString::number(row.allowMin, 'f', 2));
        auto *itmAllMax = new QTableWidgetItem(QString::number(row.allowMax, 'f', 2));
        itmUnit->setTextAlignment(Qt::AlignCenter);
        itmAllMin->setTextAlignment(Qt::AlignCenter);
        itmAllMax->setTextAlignment(Qt::AlignCenter);
        m_ui->tblDacConfig->setItem(r, DAC_COL_UNIT,   itmUnit);
        m_ui->tblDacConfig->setItem(r, DAC_COL_ALLMIN, itmAllMin);
        m_ui->tblDacConfig->setItem(r, DAC_COL_ALLMAX, itmAllMax);

        /* User Value spinbox. */
        QSpinBox *spbVal = new QSpinBox;
        spbVal->setRange(SPINBOX_RAW_MIN, SPINBOX_RAW_MAX);
        spbVal->setValue(row.lastSentVal >= 0 ? row.lastSentVal : 0);
        spbVal->setAlignment(Qt::AlignCenter);
        m_ui->tblDacConfig->setCellWidget(r, DAC_COL_USERVAL, spbVal);
    }

    m_populated = !m_interlockRows.isEmpty() || !m_dacRows.isEmpty();
}

/* ------------------------------------------------------------------ */
/* Validation                                                          */
/* ------------------------------------------------------------------ */

bool ConfigurationPage::validateAll()
{
    bool valid = true;

    for (int r = 0; r < m_interlockRows.size(); ++r) {
        const InterlockRow &ir = m_interlockRows[r];
        const QSpinBox *spbMin = qobject_cast<QSpinBox *>(
            m_ui->tblInterlockLimits->cellWidget(r, IL_COL_USERMIN));
        const QSpinBox *spbMax = qobject_cast<QSpinBox *>(
            m_ui->tblInterlockLimits->cellWidget(r, IL_COL_USERMAX));
        if (spbMin == nullptr || spbMax == nullptr) { continue; }

        const double uMin = static_cast<double>(spbMin->value());
        const double uMax = static_cast<double>(spbMax->value());

        QString errText;
        if (uMin < ir.allowMin) {
            errText = QString(QLatin1String("User Min < Allow Min (%1)")).arg(ir.allowMin);
        } else if (uMax > ir.allowMax) {
            errText = QString(QLatin1String("User Max > Allow Max (%1)")).arg(ir.allowMax);
        } else if (uMin >= uMax) {
            errText = QLatin1String("Min must be < Max");
        }

        if (!errText.isEmpty()) {
            appendLog(QString(QLatin1String("VALIDATE ERROR  %1: %2"))
                      .arg(ir.name).arg(errText));
            valid = false;
        }
    }

    for (int r = 0; r < m_dacRows.size(); ++r) {
        const DacRow &dr = m_dacRows[r];
        const QSpinBox *spbVal = qobject_cast<QSpinBox *>(
            m_ui->tblDacConfig->cellWidget(r, DAC_COL_USERVAL));
        if (spbVal == nullptr) { continue; }

        const double uVal = static_cast<double>(spbVal->value());

        QString errText;
        if (uVal < dr.allowMin) {
            errText = QString(QLatin1String("Value < Allow Min (%1)")).arg(dr.allowMin);
        } else if (uVal > dr.allowMax) {
            errText = QString(QLatin1String("Value > Allow Max (%1)")).arg(dr.allowMax);
        }

        if (!errText.isEmpty()) {
            appendLog(QString(QLatin1String("VALIDATE ERROR  %1: %2"))
                      .arg(dr.name).arg(errText));
            valid = false;
        }
    }

    return valid;
}

/* ------------------------------------------------------------------ */
/* Hardware operations                                                 */
/* ------------------------------------------------------------------ */

void ConfigurationPage::executeHardwareWrite()
{
    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("hh:mm:ss:zzz"));

    /* Write interlock min/max thresholds. */
    for (int r = 0; r < m_interlockRows.size(); ++r) {
        InterlockRow &ir = m_interlockRows[r];
        const QSpinBox *spbMin = qobject_cast<QSpinBox *>(
            m_ui->tblInterlockLimits->cellWidget(r, IL_COL_USERMIN));
        const QSpinBox *spbMax = qobject_cast<QSpinBox *>(
            m_ui->tblInterlockLimits->cellWidget(r, IL_COL_USERMAX));
        if (spbMin == nullptr || spbMax == nullptr) { continue; }

        const U16BIT rawMin = static_cast<U16BIT>(spbMin->value());
        const U16BIT rawMax = static_cast<U16BIT>(spbMax->value());

        const S32BIT resMin = m_wrapper->writeRegister(ir.minThreshAddr, rawMin);
        const S32BIT resMax = m_wrapper->writeRegister(ir.maxThreshAddr, rawMax);

        ir.lastSentMin = static_cast<int>(rawMin);
        ir.lastSentMax = static_cast<int>(rawMax);

        const QString stMin = (resMin == ERR_SUCCESS) ? QLatin1String("SENT") : QLatin1String("ERR");
        const QString stMax = (resMax == ERR_SUCCESS) ? QLatin1String("SENT") : QLatin1String("ERR");

        /* Format: hh:mm:ss:zzz;param_min;written;—;SENT/ERR */
        const QString lineMin = QString(QLatin1String("%1;%2_Min;%3;—;%4"))
            .arg(ts).arg(ir.name).arg(rawMin).arg(stMin);
        const QString lineMax = QString(QLatin1String("%1;%2_Max;%3;—;%4"))
            .arg(ts).arg(ir.name).arg(rawMax).arg(stMax);
        appendLog(lineMin);
        appendLog(lineMax);
        writeLogEntry(lineMin);
        writeLogEntry(lineMax);
    }

    /* Write DAC set values. */
    for (int r = 0; r < m_dacRows.size(); ++r) {
        DacRow &dr = m_dacRows[r];
        const QSpinBox *spbVal = qobject_cast<QSpinBox *>(
            m_ui->tblDacConfig->cellWidget(r, DAC_COL_USERVAL));
        if (spbVal == nullptr) { continue; }

        const U16BIT rawVal = static_cast<U16BIT>(spbVal->value());
        const S32BIT res    = m_wrapper->updateDacValue(dr.setAddr, rawVal);
        dr.lastSentVal      = static_cast<int>(rawVal);

        const QString st = (res == ERR_SUCCESS) ? QLatin1String("SENT") : QLatin1String("ERR");
        const QString line = QString(QLatin1String("%1;%2;%3;—;%4"))
            .arg(ts).arg(dr.name).arg(rawVal).arg(st);
        appendLog(line);
        writeLogEntry(line);
    }
}

void ConfigurationPage::executeVerify()
{
    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("hh:mm:ss:zzz"));

    /* Verify interlock thresholds. */
    for (int r = 0; r < m_interlockRows.size(); ++r) {
        const InterlockRow &ir = m_interlockRows[r];
        if (ir.lastSentMin < 0) { continue; }

        U16BIT rbMin = 0U;
        U16BIT rbMax = 0U;
        m_wrapper->readRegister(ir.minThreshAddr, rbMin);
        m_wrapper->readRegister(ir.maxThreshAddr, rbMax);

        const bool minOk = (static_cast<int>(rbMin) == ir.lastSentMin);
        const bool maxOk = (static_cast<int>(rbMax) == ir.lastSentMax);

        const QString lineMin = QString(QLatin1String("%1;%2_Min;%3;%4;%5"))
            .arg(ts).arg(ir.name)
            .arg(ir.lastSentMin).arg(rbMin)
            .arg(minOk ? QLatin1String("MATCH") : QLatin1String("MISMATCH"));
        const QString lineMax = QString(QLatin1String("%1;%2_Max;%3;%4;%5"))
            .arg(ts).arg(ir.name)
            .arg(ir.lastSentMax).arg(rbMax)
            .arg(maxOk ? QLatin1String("MATCH") : QLatin1String("MISMATCH"));

        appendLog(lineMin);
        appendLog(lineMax);
        writeLogEntry(lineMin);
        writeLogEntry(lineMax);
    }

    /* Verify DAC set values. */
    for (int r = 0; r < m_dacRows.size(); ++r) {
        const DacRow &dr = m_dacRows[r];
        if (dr.lastSentVal < 0) { continue; }

        U16BIT rbVal = 0U;
        m_wrapper->readRegister(dr.setAddr, rbVal);

        const bool ok   = (static_cast<int>(rbVal) == dr.lastSentVal);
        const QString line = QString(QLatin1String("%1;%2;%3;%4;%5"))
            .arg(ts).arg(dr.name)
            .arg(dr.lastSentVal).arg(rbVal)
            .arg(ok ? QLatin1String("MATCH") : QLatin1String("MISMATCH"));

        appendLog(line);
        writeLogEntry(line);
    }
}

/* ------------------------------------------------------------------ */
/* Database backup                                                     */
/* ------------------------------------------------------------------ */

void ConfigurationPage::saveToDatabase()
{
    if (!ConfigDatabase::isOpen()) { return; }

    QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));

    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("yyyy-MM-dd HH:mm:ss"));

    if (!db.transaction()) {
        LogError("Database", "ConfigurationPage::saveToDatabase", ERR_FAILURE);
        return;
    }

    QSqlQuery q(db);

    /* Upsert interlock limits. */
    for (int r = 0; r < m_interlockRows.size(); ++r) {
        InterlockRow &ir = m_interlockRows[r];
        if (ir.lastSentMin < 0) { continue; }

        if (ir.savedId >= 0) {
            q.prepare(QLatin1String(
                "UPDATE config_interlock_limits "
                "SET parameter_name=?,user_min=?,user_max=?,last_updated=? "
                "WHERE parameter_id=?"));
            q.addBindValue(ir.name);
            q.addBindValue(static_cast<double>(ir.lastSentMin));
            q.addBindValue(static_cast<double>(ir.lastSentMax));
            q.addBindValue(ts);
            q.addBindValue(ir.savedId);
        } else {
            q.prepare(QLatin1String(
                "INSERT INTO config_interlock_limits "
                "(parameter_name,user_min,user_max,last_updated) "
                "VALUES (?,?,?,?)"));
            q.addBindValue(ir.name);
            q.addBindValue(static_cast<double>(ir.lastSentMin));
            q.addBindValue(static_cast<double>(ir.lastSentMax));
            q.addBindValue(ts);
        }

        if (!q.exec()) {
            db.rollback();
            LogError("Database", "ConfigurationPage::saveToDatabase", ERR_FAILURE);
            QMessageBox::warning(this, QLatin1String("Database Error"),
                QLatin1String("Failed to save interlock limits. Transaction rolled back."));
            return;
        }
        if (ir.savedId < 0) {
            ir.savedId = q.lastInsertId().toInt();
        }
    }

    /* Upsert DAC runtime. */
    for (int r = 0; r < m_dacRows.size(); ++r) {
        DacRow &dr = m_dacRows[r];
        if (dr.lastSentVal < 0) { continue; }

        if (dr.savedId >= 0) {
            q.prepare(QLatin1String(
                "UPDATE config_dac_runtime "
                "SET parameter_name=?,user_value=?,last_updated=? "
                "WHERE parameter_id=?"));
            q.addBindValue(dr.name);
            q.addBindValue(static_cast<double>(dr.lastSentVal));
            q.addBindValue(ts);
            q.addBindValue(dr.savedId);
        } else {
            q.prepare(QLatin1String(
                "INSERT INTO config_dac_runtime "
                "(parameter_name,user_value,last_updated) "
                "VALUES (?,?,?)"));
            q.addBindValue(dr.name);
            q.addBindValue(static_cast<double>(dr.lastSentVal));
            q.addBindValue(ts);
        }

        if (!q.exec()) {
            db.rollback();
            LogError("Database", "ConfigurationPage::saveToDatabase", ERR_FAILURE);
            QMessageBox::warning(this, QLatin1String("Database Error"),
                QLatin1String("Failed to save DAC runtime values. Transaction rolled back."));
            return;
        }
        if (dr.savedId < 0) {
            dr.savedId = q.lastInsertId().toInt();
        }
    }

    /* Update config_summary inside the same transaction. */
    const QString appDir = QCoreApplication::applicationDirPath();
    if (ConfigDatabase::saveSummary(appDir) != ERR_SUCCESS) {
        db.rollback();
        LogError("Database", "ConfigurationPage::saveToDatabase (summary)", ERR_FAILURE);
        return;
    }

    db.commit();
}

/* ------------------------------------------------------------------ */
/* Button slots                                                        */
/* ------------------------------------------------------------------ */

void ConfigurationPage::onBtnUpdateClicked()
{
    if (!ConfigDatabase::isOpen()) {
        setFooterStatus(QLatin1String("No database open."));
        return;
    }
    if (m_interlockRows.isEmpty() && m_dacRows.isEmpty()) {
        setFooterStatus(QLatin1String("No parameters loaded."));
        return;
    }

    appendLog(QLatin1String("--- Update started ---"));

    if (!validateAll()) {
        setFooterStatus(QLatin1String("Validation failed — see Configuration Status."));
        appendLog(QLatin1String("--- Update aborted (validation failed) ---"));
        const std::string un = m_username.toStdString();
        LogAction(un.c_str(), "Configuration", "Update", "FAILURE");
        return;
    }

    executeHardwareWrite();
    saveToDatabase();

    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("hh:mm:ss"));
    setFooterStatus(QString(QLatin1String("Update complete [%1]")).arg(ts));
    appendLog(QLatin1String("--- Update complete ---"));

    const std::string un = m_username.toStdString();
    LogAction(un.c_str(), "Configuration", "Update", "SUCCESS");
}

void ConfigurationPage::onBtnVerifyClicked()
{
    bool hasData = false;
    for (const InterlockRow &ir : m_interlockRows) {
        if (ir.lastSentMin >= 0) { hasData = true; break; }
    }
    if (!hasData) {
        for (const DacRow &dr : m_dacRows) {
            if (dr.lastSentVal >= 0) { hasData = true; break; }
        }
    }
    if (!hasData) {
        setFooterStatus(QLatin1String("Nothing to verify — run Update first."));
        return;
    }

    appendLog(QLatin1String("--- Verify started ---"));
    executeVerify();

    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("hh:mm:ss"));
    setFooterStatus(QString(QLatin1String("Verify complete [%1]")).arg(ts));
    appendLog(QLatin1String("--- Verify complete ---"));

    const std::string un = m_username.toStdString();
    LogAction(un.c_str(), "Configuration", "Verify", "SUCCESS");
}

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

void ConfigurationPage::appendLog(const QString &entry)
{
    m_ui->edtLiveLog->appendPlainText(entry);
}

void ConfigurationPage::writeLogEntry(const QString &line)
{
    if (m_logFilePath.isEmpty()) {
        const QString appDir = QCoreApplication::applicationDirPath();
        const QString dateDir = QDate::currentDate().toString(QLatin1String("yyyy-MM-dd"));
        const QString dir = appDir + QLatin1String("/Reports/") + dateDir;
        QDir().mkpath(dir);
        const QString timePart = QTime::currentTime().toString(QLatin1String("hhmmss"));
        m_logFilePath = dir + QLatin1String("/dp_app_configuration_") + timePart + QLatin1String(".log");
    }

    QFile f(m_logFilePath);
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        QTextStream out(&f);
        out << line << "\n";
    }
}

void ConfigurationPage::setFooterStatus(const QString &text)
{
    m_ui->lblFooterStatus->setText(text);
}

U16BIT ConfigurationPage::hexToAddr(const QString &hex)
{
    bool ok = false;
    const uint val = hex.toUInt(&ok, 16);
    return ok ? static_cast<U16BIT>(val) : static_cast<U16BIT>(0U);
}
