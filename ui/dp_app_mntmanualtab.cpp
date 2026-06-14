/**
 * @file dp_app_mntmanualtab.cpp
 * @brief Maintenance panel — Manual Operations tab implementation.
 */

#include "dp_app_mntmanualtab.h"
#include "ui_dp_app_mntmanualtab.h"

#include "module/communication/dp_wrp_productpro.h"
#include "common/Types.h"

#include <QComboBox>
#include <QSpinBox>
#include <QScrollBar>
#include <QHeaderView>
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDate>
#include <QTime>
#include <QSettings>
#include <QCoreApplication>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QTimer>

#include <algorithm>
#include <string>

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

MntManualTab::MntManualTab(const QString &username,
                           ProductWrapper *comm,
                           QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::MntManualTab)
    , m_comm(comm)
    , m_username(username)
    , m_seqState(SeqState::Idle)
    , m_seqRow(0)
    , m_seqTimer(new QTimer(this))
{
    m_ui->setupUi(this);

    /* Read product settings for log file naming. */
    const QString appDir = QCoreApplication::applicationDirPath();
    QSettings cfg(appDir + QLatin1String("/settings.ini"), QSettings::IniFormat);
    m_productId  = cfg.value(QLatin1String("product_id"),
                             QLatin1String("dp_app")).toString();
    m_reportsDir = appDir + QLatin1String("/Reports");

    /* Hex validators for register address and write data fields. */
    const QRegularExpression hexPattern(QLatin1String("[0-9A-Fa-f]{0,4}"));
    m_ui->edtRegAddress->setValidator(
        new QRegularExpressionValidator(hexPattern, this));
    m_ui->edtWriteData->setValidator(
        new QRegularExpressionValidator(hexPattern, this));

    /* Auto-uppercase on hex inputs. */
    connect(m_ui->edtRegAddress, &QLineEdit::textEdited,
            this, [this](const QString &t) {
        const int pos = m_ui->edtRegAddress->cursorPosition();
        m_ui->edtRegAddress->setText(t.toUpper());
        m_ui->edtRegAddress->setCursorPosition(pos);
    });
    connect(m_ui->edtWriteData, &QLineEdit::textEdited,
            this, [this](const QString &t) {
        const int pos = m_ui->edtWriteData->cursorPosition();
        m_ui->edtWriteData->setText(t.toUpper());
        m_ui->edtWriteData->setCursorPosition(pos);
    });

    /* Radio button drives Write Data field and Execute label. */
    connect(m_ui->rdoRead, &QRadioButton::toggled,
            this, &MntManualTab::onRdoReadToggled);

    /* Register R/W panel. */
    connect(m_ui->btnExecute, &QPushButton::clicked,
            this, &MntManualTab::onBtnExecuteClicked);

    /* Sequence table management. */
    connect(m_ui->btnAddRow,    &QPushButton::clicked,
            this, &MntManualTab::onBtnAddRowClicked);
    connect(m_ui->btnDeleteRow, &QPushButton::clicked,
            this, &MntManualTab::onBtnDeleteRowClicked);
    connect(m_ui->btnImport,    &QPushButton::clicked,
            this, &MntManualTab::onBtnImportClicked);
    connect(m_ui->btnExport,    &QPushButton::clicked,
            this, &MntManualTab::onBtnExportClicked);

    /* Sequence execution control. */
    connect(m_ui->btnGo,   &QPushButton::clicked,
            this, &MntManualTab::onBtnGoClicked);
    connect(m_ui->btnHold, &QPushButton::clicked,
            this, &MntManualTab::onBtnHoldClicked);
    connect(m_ui->btnStop, &QPushButton::clicked,
            this, &MntManualTab::onBtnStopClicked);

    /* Single-shot timer drives sequence row execution. */
    m_seqTimer->setSingleShot(true);
    connect(m_seqTimer, &QTimer::timeout,
            this, &MntManualTab::onSequenceTimer);

    /* Live log viewer: limit block count to prevent unbounded memory use. */
    m_ui->edtLiveLog->setMaximumBlockCount(500);

    /* Sequence table column widths. */
    m_ui->tblSequence->setColumnWidth(0, 70);
    m_ui->tblSequence->setColumnWidth(1, 70);
    m_ui->tblSequence->setColumnWidth(2, 70);
    m_ui->tblSequence->setColumnWidth(3, 80);
    m_ui->tblSequence->setColumnWidth(4, 80);
    m_ui->tblSequence->horizontalHeader()->setStretchLastSection(true);

    applySeqState(SeqState::Idle);
}

MntManualTab::~MntManualTab()
{
    m_seqTimer->stop();
    closeMaintenanceLog();
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Private slots — Register R/W panel                                 */
/* ------------------------------------------------------------------ */

void MntManualTab::onRdoReadToggled(bool checked)
{
    m_ui->edtWriteData->setEnabled(!checked);
    m_ui->btnExecute->setText(checked ? QLatin1String("Read")
                                      : QLatin1String("Write"));
    if (checked) {
        m_ui->edtWriteData->clear();
        m_ui->edtResult->clear();
    }
}

void MntManualTab::onBtnExecuteClicked()
{
    const QString addrText = m_ui->edtRegAddress->text().toUpper().trimmed();
    if (addrText.isEmpty()) {
        m_ui->edtRegAddress->setFocus();
        return;
    }
    bool ok = false;
    const quint16 addr = static_cast<quint16>(addrText.toUInt(&ok, 16));
    if (!ok) {
        m_ui->edtRegAddress->setFocus();
        return;
    }

    const QString hexAddr =
        QString("%1").arg(addr, 4, 16, QChar('0')).toUpper();

    if (m_ui->rdoRead->isChecked()) {
        U16BIT value = 0U;
        const S32BIT result =
            m_comm ? m_comm->readRegister(addr, value) : -1;
        const QString hexVal =
            QString("%1").arg(value, 4, 16, QChar('0')).toUpper();
        const QString status = (result == 0) ? QLatin1String("SUCCESS") : QLatin1String("FAILURE");

        m_ui->edtResult->setText((result == 0) ? hexVal : QLatin1String("ERR"));
        appendLog(currentTimestamp() + QLatin1String("  READ   addr=") + hexAddr +
                  QLatin1String("  data=") + hexVal + QLatin1String("  ") + status);
    } else {
        const QString dataText = m_ui->edtWriteData->text().toUpper().trimmed();
        if (dataText.isEmpty()) {
            m_ui->edtWriteData->setFocus();
            return;
        }
        const quint16 data = static_cast<quint16>(dataText.toUInt(&ok, 16));
        if (!ok) {
            m_ui->edtWriteData->setFocus();
            return;
        }
        const QString hexData =
            QString("%1").arg(data, 4, 16, QChar('0')).toUpper();
        const S32BIT result =
            m_comm ? m_comm->writeRegister(addr, data) : -1;
        const QString status = (result == 0) ? QLatin1String("SUCCESS") : QLatin1String("FAILURE");

        m_ui->edtResult->setText((result == 0) ? QLatin1String("OK") : QLatin1String("ERR"));
        appendLog(currentTimestamp() + QLatin1String("  WRITE  addr=") + hexAddr +
                  QLatin1String("  data=") + hexData + QLatin1String("  ") + status);
    }
}

/* ------------------------------------------------------------------ */
/* Private slots — Sequence table management                          */
/* ------------------------------------------------------------------ */

void MntManualTab::onBtnAddRowClicked()
{
    addTableRow("READ", "0000", "0000", 200, 1, QString());
}

void MntManualTab::onBtnDeleteRowClicked()
{
    const int row = m_ui->tblSequence->currentRow();
    if (row >= 0) {
        m_ui->tblSequence->removeRow(row);
    }
}

void MntManualTab::onBtnImportClicked()
{
    const QString path = QFileDialog::getOpenFileName(
        this,
        QLatin1String("Import Sequence"),
        QString(),
        QLatin1String("CSV Files (*.csv);;All Files (*)"));
    if (path.isEmpty()) { return; }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QLatin1String("Import Failed"),
                             QLatin1String("Cannot open: ") +
                             QFileInfo(path).fileName());
        appendLog(currentTimestamp() + QLatin1String("  FILE_IMPORT  seq=NONE  file=") +
                  QFileInfo(path).fileName() + QLatin1String("  FAILURE"));
        return;
    }

    m_ui->tblSequence->setRowCount(0);

    static const QRegularExpression hexRe(QLatin1String("^[0-9A-Fa-f]{1,4}$"));
    static const QRegularExpression alnumRe(QLatin1String("[^A-Za-z0-9]"));

    QTextStream in(&file);
    int imported = 0;
    int skipped  = 0;
    bool firstLine = true;

    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty()) { continue; }

        const QStringList parts = line.split(QLatin1Char(';'));
        if (parts.size() < 6) { ++skipped; continue; }

        const QString action = parts.at(0).trimmed().toUpper();

        if (firstLine && action == QLatin1String("ACTION")) {
            firstLine = false;
            continue;
        }
        firstLine = false;

        if (action != QLatin1String("READ") &&
            action != QLatin1String("WRITE")) {
            ++skipped;
            continue;
        }

        const QString reg  = parts.at(1).trimmed().toUpper();
        const QString data = parts.at(2).trimmed().toUpper();

        if (!hexRe.match(reg).hasMatch()) { ++skipped; continue; }
        if (action == QLatin1String("WRITE") &&
            !hexRe.match(data).hasMatch())  { ++skipped; continue; }

        bool ok = false;
        int delay = parts.at(3).trimmed().toInt(&ok);
        if (!ok) { delay = 200; }
        delay = qBound(10, delay, 5000);

        int count = parts.at(4).trimmed().toInt(&ok);
        if (!ok) { count = 1; }
        count = qBound(1, count, 65535);

        QString seqName = parts.at(5).trimmed();
        seqName.remove(alnumRe);
        seqName = seqName.left(4).toUpper();

        addTableRow(action, reg, data, delay, count, seqName);
        ++imported;
    }
    file.close();

    QString seqNameForLog = QLatin1String("NONE");
    if (m_ui->tblSequence->rowCount() > 0) {
        const QTableWidgetItem *nameItem = m_ui->tblSequence->item(0, 5);
        if (nameItem && !nameItem->text().isEmpty()) {
            seqNameForLog = nameItem->text();
        }
    }

    appendLog(currentTimestamp() + QLatin1String("  FILE_IMPORT  seq=") + seqNameForLog +
              QLatin1String("  file=") + QFileInfo(path).fileName() + QLatin1String("  SUCCESS"));

    QMessageBox::information(
        this,
        QLatin1String("Import Complete"),
        QString("%1 row(s) imported, %2 row(s) skipped.")
            .arg(imported).arg(skipped));
}

void MntManualTab::onBtnExportClicked()
{
    if (m_ui->tblSequence->rowCount() == 0) {
        QMessageBox::information(this, QLatin1String("Export"),
                                 QLatin1String("No rows to export."));
        return;
    }

    const QString path = QFileDialog::getSaveFileName(
        this,
        QLatin1String("Export Sequence"),
        QString(),
        QLatin1String("CSV Files (*.csv)"));
    if (path.isEmpty()) { return; }

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QLatin1String("Export Failed"),
                             QLatin1String("Cannot write: ") +
                             QFileInfo(path).fileName());
        appendLog(currentTimestamp() + QLatin1String("  FILE_EXPORT  seq=NONE  file=") +
                  QFileInfo(path).fileName() + QLatin1String("  FAILURE"));
        return;
    }

    QTextStream out(&file);
    out << "Action;RegisterAddress;Data;Delay_ms;Data_Count;Sequence_Name\n";

    const int rows = m_ui->tblSequence->rowCount();
    QString seqNameForLog = QLatin1String("NONE");

    for (int r = 0; r < rows; ++r) {
        RowData rd;
        if (!readTableRow(r, rd)) { continue; }
        if (r == 0 && !rd.seqName.isEmpty()) { seqNameForLog = rd.seqName; }

        out << rd.action
            << ';'
            << QString("%1").arg(rd.regAddr,   4, 16, QChar('0')).toUpper()
            << ';'
            << QString("%1").arg(rd.writeData, 4, 16, QChar('0')).toUpper()
            << ';'
            << rd.delayMs
            << ';'
            << rd.dataCount
            << ';'
            << rd.seqName
            << '\n';
    }
    file.close();

    appendLog(currentTimestamp() + QLatin1String("  FILE_EXPORT  seq=") + seqNameForLog +
              QLatin1String("  file=") + QFileInfo(path).fileName() + QLatin1String("  SUCCESS"));
}

/* ------------------------------------------------------------------ */
/* Private slots — Sequence execution                                 */
/* ------------------------------------------------------------------ */

void MntManualTab::onBtnGoClicked()
{
    if (m_seqState == SeqState::Paused) {
        /* Resume from the held position. */
        applySeqState(SeqState::Running);
        m_seqTimer->start(0);
        return;
    }

    const int rowCount = m_ui->tblSequence->rowCount();
    if (rowCount == 0) { return; }

    /* Start from the currently selected row (fall back to row 0). */
    m_seqRow = m_ui->tblSequence->currentRow();
    if (m_seqRow < 0) { m_seqRow = 0; }

    /* Derive the sequence name for the log file from the starting row. */
    RowData startRow;
    QString seqName = QLatin1String("NONE");
    if (readTableRow(m_seqRow, startRow) && !startRow.seqName.isEmpty()) {
        seqName = startRow.seqName;
    }

    openMaintenanceLog(seqName);
    applySeqState(SeqState::Running);
    m_seqTimer->start(0); /* execute first row immediately */
}

void MntManualTab::onBtnHoldClicked()
{
    m_seqTimer->stop();
    applySeqState(SeqState::Paused);
}

void MntManualTab::onBtnStopClicked()
{
    m_seqTimer->stop();
    m_seqRow = 0;
    m_ui->tblSequence->clearSelection();
    applySeqState(SeqState::Idle);
}

void MntManualTab::onSequenceTimer()
{
    if (m_seqState != SeqState::Running) { return; }

    const int rowCount = m_ui->tblSequence->rowCount();
    if (m_seqRow >= rowCount) {
        applySeqState(SeqState::Idle);
        return;
    }

    m_ui->tblSequence->selectRow(m_seqRow);

    RowData row;
    if (!readTableRow(m_seqRow, row)) {
        appendLog(currentTimestamp() + QLatin1String("  ERROR   addr=----  VALIDATION_FAILURE"));
        ++m_seqRow;
        if (m_seqRow < m_ui->tblSequence->rowCount()) {
            m_seqTimer->start(200);
        } else {
            applySeqState(SeqState::Idle);
        }
        return;
    }

    const QString hexAddr =
        QString("%1").arg(row.regAddr, 4, 16, QChar('0')).toUpper();
    const int delayMs = row.delayMs;

    if (row.action == QLatin1String("READ")) {
        const int count = qMax(1, row.dataCount);
        for (int i = 0; i < count; ++i) {
            U16BIT value = 0U;
            const S32BIT result =
                m_comm ? m_comm->readRegister(row.regAddr, value) : -1;
            const QString hexVal =
                QString("%1").arg(value, 4, 16, QChar('0')).toUpper();
            const QString status = (result == 0) ? QLatin1String("SUCCESS") : QLatin1String("FAILURE");
            appendLog(currentTimestamp() + QLatin1String("  READ   addr=") + hexAddr +
                      QLatin1String("  data=") + hexVal + QLatin1String("  ") + status);
        }
    } else {
        const QString hexData =
            QString("%1").arg(row.writeData, 4, 16, QChar('0')).toUpper();
        const S32BIT result =
            m_comm ? m_comm->writeRegister(row.regAddr, row.writeData) : -1;
        const QString status = (result == 0) ? QLatin1String("SUCCESS") : QLatin1String("FAILURE");
        appendLog(currentTimestamp() + QLatin1String("  WRITE  addr=") + hexAddr +
                  QLatin1String("  data=") + hexData + QLatin1String("  ") + status);
    }

    ++m_seqRow;
    /* Schedule next row only if still Running. */
    if (m_seqState == SeqState::Running) {
        if (m_seqRow < m_ui->tblSequence->rowCount()) {
            m_seqTimer->start(delayMs);
        } else {
            applySeqState(SeqState::Idle);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void MntManualTab::addTableRow(const QString &action,
                               const QString &reg,
                               const QString &data,
                               int delay, int count,
                               const QString &name)
{
    const int row = m_ui->tblSequence->rowCount();
    m_ui->tblSequence->insertRow(row);

    /* Column 0 — Action (QComboBox). */
    QComboBox *cmbAction = new QComboBox;
    cmbAction->addItem(QLatin1String("READ"));
    cmbAction->addItem(QLatin1String("WRITE"));
    const QString actionUp = action.toUpper();
    cmbAction->setCurrentText(
        (actionUp == QLatin1String("WRITE")) ? QLatin1String("WRITE")
                                             : QLatin1String("READ"));
    m_ui->tblSequence->setCellWidget(row, 0, cmbAction);

    /* Column 1 — Register address. */
    QTableWidgetItem *regItem =
        new QTableWidgetItem(reg.toUpper().rightJustified(4, QChar('0')));
    regItem->setTextAlignment(Qt::AlignCenter);
    m_ui->tblSequence->setItem(row, 1, regItem);

    /* Column 2 — Write data. */
    QTableWidgetItem *dataItem =
        new QTableWidgetItem(data.toUpper().rightJustified(4, QChar('0')));
    dataItem->setTextAlignment(Qt::AlignCenter);
    m_ui->tblSequence->setItem(row, 2, dataItem);

    /* Column 3 — Delay_ms (QSpinBox). */
    QSpinBox *spbDelay = new QSpinBox;
    spbDelay->setRange(10, 5000);
    spbDelay->setValue(qBound(10, delay, 5000));
    spbDelay->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_ui->tblSequence->setCellWidget(row, 3, spbDelay);

    /* Column 4 — Data_Count (QSpinBox). */
    QSpinBox *spbCount = new QSpinBox;
    spbCount->setRange(1, 65535);
    spbCount->setValue(qBound(1, count, 65535));
    spbCount->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_ui->tblSequence->setCellWidget(row, 4, spbCount);

    /* Column 5 — Sequence name (max 4 alphanumeric chars). */
    QTableWidgetItem *nameItem =
        new QTableWidgetItem(name.left(4).toUpper());
    nameItem->setTextAlignment(Qt::AlignCenter);
    m_ui->tblSequence->setItem(row, 5, nameItem);
}

bool MntManualTab::readTableRow(int row, RowData &out) const
{
    if (row < 0 || row >= m_ui->tblSequence->rowCount()) { return false; }

    /* Action from QComboBox. */
    const QComboBox *cmbAction =
        qobject_cast<const QComboBox *>(
            m_ui->tblSequence->cellWidget(row, 0));
    out.action = cmbAction ? cmbAction->currentText() : QString();
    if (out.action != QLatin1String("READ") &&
        out.action != QLatin1String("WRITE")) {
        return false;
    }

    /* Register address from text item. */
    const QTableWidgetItem *regItem = m_ui->tblSequence->item(row, 1);
    const QString regText = regItem ? regItem->text().trimmed() : QString();
    if (regText.isEmpty()) { return false; }
    bool ok = false;
    out.regAddr = static_cast<quint16>(regText.toUInt(&ok, 16));
    if (!ok) { return false; }

    /* Write data from text item (0x0000 for READ rows is acceptable). */
    const QTableWidgetItem *dataItem = m_ui->tblSequence->item(row, 2);
    const QString dataText = dataItem ? dataItem->text().trimmed()
                                       : QLatin1String("0000");
    out.writeData = static_cast<quint16>(
        dataText.isEmpty() ? 0U : dataText.toUInt(nullptr, 16));

    /* Delay from QSpinBox. */
    const QSpinBox *spbDelay =
        qobject_cast<const QSpinBox *>(
            m_ui->tblSequence->cellWidget(row, 3));
    out.delayMs = spbDelay ? spbDelay->value() : 200;

    /* Data_Count from QSpinBox. */
    const QSpinBox *spbCount =
        qobject_cast<const QSpinBox *>(
            m_ui->tblSequence->cellWidget(row, 4));
    out.dataCount = spbCount ? spbCount->value() : 1;

    /* Sequence name. */
    const QTableWidgetItem *nameItem = m_ui->tblSequence->item(row, 5);
    out.seqName = nameItem ? nameItem->text() : QString();

    return true;
}

void MntManualTab::applySeqState(SeqState state)
{
    m_seqState = state;
    const bool isIdle    = (state == SeqState::Idle);
    const bool isRunning = (state == SeqState::Running);
    const bool isPaused  = (state == SeqState::Paused);

    m_ui->btnGo->setEnabled(isIdle || isPaused);
    m_ui->btnHold->setEnabled(isRunning);
    m_ui->btnStop->setEnabled(isRunning || isPaused);

    if (isIdle) {
        closeMaintenanceLog();
    }
}

void MntManualTab::appendLog(const QString &entry)
{
    m_ui->edtLiveLog->appendPlainText(entry);
    m_ui->edtLiveLog->verticalScrollBar()->setValue(
        m_ui->edtLiveLog->verticalScrollBar()->maximum());

    if (m_logFile.is_open()) {
        m_logFile << entry.toStdString() << '\n';
        m_logFile.flush();
    }
}

bool MntManualTab::openMaintenanceLog(const QString &seqName)
{
    closeMaintenanceLog();

    const QString datePath  = QDate::currentDate().toString(QLatin1String("yyyy-MM-dd"));
    const QString timeSuffix = QTime::currentTime().toString(QLatin1String("hhmmss"));
    const QString dirPath   = m_reportsDir + QLatin1Char('/') + datePath;

    if (!QDir().mkpath(dirPath)) { return false; }

    const QString name =
        seqName.isEmpty() ? QLatin1String("NONE") : seqName.left(4).toUpper();
    const QString filePath = dirPath + QLatin1Char('/') +
                             m_productId + "_SEQ" + name + "_" +
                             timeSuffix + ".log";

    m_logFile.open(filePath.toStdString(), std::ios::out | std::ios::app);
    return m_logFile.is_open();
}

void MntManualTab::closeMaintenanceLog()
{
    if (m_logFile.is_open()) {
        m_logFile.flush();
        m_logFile.close();
    }
}

/* static */
QString MntManualTab::currentTimestamp()
{
    return QTime::currentTime().toString(QLatin1String("hh:mm:ss:zzz"));
}
