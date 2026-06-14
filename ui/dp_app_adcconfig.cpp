/**
 * @file dp_app_adcconfig.cpp
 * @brief ADC Configuration tab implementation.
 */

#include "dp_app_adcconfig.h"
#include "ui_dp_app_adcconfig.h"
#include "module/configdb/dp_app_configdb.h"

#include <QSqlTableModel>
#include <QSqlRecord>
#include <QSqlQuery>
#include <QSqlDatabase>
#include <QItemSelectionModel>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QRegularExpressionValidator>

#include "module/logging/dp_wrp_loggingpro.h"

#include <string>

static const char * const TABLE_NAME = "config_adc";

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

AdcConfigPage::AdcConfigPage(const QString &username, QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::AdcConfigPage)
    , m_model(nullptr)
    , m_currentRow(-1)
    , m_username(username)
{
    m_ui->setupUi(this);
    setupHexValidators();
    clearEditor();

    connect(m_ui->btnAdd,       &QPushButton::clicked, this, &AdcConfigPage::onAddClicked);
    connect(m_ui->btnDelete,    &QPushButton::clicked, this, &AdcConfigPage::onDeleteClicked);
    connect(m_ui->btnDuplicate, &QPushButton::clicked, this, &AdcConfigPage::onDuplicateClicked);
    connect(m_ui->btnSave,      &QPushButton::clicked, this, &AdcConfigPage::onSaveClicked);
    connect(m_ui->btnLoad,      &QPushButton::clicked, this, &AdcConfigPage::onLoadClicked);
}

AdcConfigPage::~AdcConfigPage()
{
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Public                                                              */
/* ------------------------------------------------------------------ */

void AdcConfigPage::detachDatabase()
{
    if (m_model == nullptr) { return; }
    if (m_ui->tblParameters->selectionModel() != nullptr) {
        disconnect(m_ui->tblParameters->selectionModel(),
                   &QItemSelectionModel::currentRowChanged,
                   this, &AdcConfigPage::onSelectionChanged);
    }
    m_ui->tblParameters->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
    clearEditor();
}

void AdcConfigPage::refreshFromDatabase()
{
    if (!ConfigDatabase::isOpen()) { return; }

    /* Disconnect old selection signal before replacing the model. */
    if (m_model != nullptr) {
        if (m_ui->tblParameters->selectionModel() != nullptr) {
            disconnect(m_ui->tblParameters->selectionModel(),
                       &QItemSelectionModel::currentRowChanged,
                       this, &AdcConfigPage::onSelectionChanged);
        }
        m_ui->tblParameters->setModel(nullptr);
        delete m_model;
        m_model = nullptr;
    }

    m_model = new QSqlTableModel(
        this, QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME)));
    m_model->setTable(QLatin1String(TABLE_NAME));
    m_model->setSort(1, Qt::AscendingOrder); /* sort by sequence_no */
    m_model->setHeaderData(0, Qt::Horizontal, QLatin1String("ID"));
    m_model->setHeaderData(1, Qt::Horizontal, QLatin1String("Seq No"));
    m_model->setHeaderData(2, Qt::Horizontal, QLatin1String("Name"));
    m_model->select();

    m_ui->tblParameters->setModel(m_model);
    m_ui->tblParameters->horizontalHeader()->setStretchLastSection(true);
    m_ui->tblParameters->verticalHeader()->setVisible(false);
    m_ui->tblParameters->verticalHeader()->setDefaultSectionSize(22);
    m_ui->tblParameters->setColumnWidth(0, 40);
    m_ui->tblParameters->setColumnWidth(1, 60);

    /* Hide columns beyond the 3 list columns. */
    for (int col = 3; col < m_model->columnCount(); ++col) {
        m_ui->tblParameters->hideColumn(col);
    }

    connect(m_ui->tblParameters->selectionModel(),
            &QItemSelectionModel::currentRowChanged,
            this, &AdcConfigPage::onSelectionChanged);

    m_currentRow = -1;
    clearEditor();
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void AdcConfigPage::setupHexValidators()
{
    QRegularExpressionValidator *v = new QRegularExpressionValidator(
        QRegularExpression(QLatin1String("[0-9A-Fa-f]{0,4}")), this);

    QLineEdit * const hexEdits[] = {
        m_ui->edtObsValueRegAddr,
        m_ui->edtErrValueRegAddr,
        m_ui->edtInterlockRegAddr,
        m_ui->edtBypassRegAddr,
        m_ui->edtInterlockResetRegAddr,
        m_ui->edtMinThreshRegAddr,
        m_ui->edtMaxThreshRegAddr
    };
    static constexpr int HEX_COUNT = 7;

    for (int i = 0; i < HEX_COUNT; ++i) {
        hexEdits[i]->setValidator(v);
        connect(hexEdits[i], &QLineEdit::textEdited,
                hexEdits[i], [edit = hexEdits[i]](const QString &text) {
            const QString upper = text.toUpper();
            if (upper != text) {
                const int cur = edit->cursorPosition();
                edit->setText(upper);
                edit->setCursorPosition(cur);
            }
        });
    }
}

void AdcConfigPage::populateEditor(int row)
{
    if (row < 0 || m_model == nullptr || row >= m_model->rowCount()) {
        clearEditor();
        return;
    }
    const QSqlRecord rec = m_model->record(row);
    m_ui->lblParameterId->setText(rec.value("parameter_id").toString());
    m_ui->spbSequenceNo->setValue(rec.value("sequence_no").toInt());
    m_ui->edtParameterName->setText(rec.value("parameter_name").toString());
    m_ui->edtUnit->setText(rec.value("unit").toString());
    m_ui->dspMinimum->setValue(rec.value("minimum").toDouble());
    m_ui->dspMaximum->setValue(rec.value("maximum").toDouble());
    m_ui->edtEuExpression->setText(rec.value("eu_expression").toString());
    m_ui->edtObsValueRegAddr->setText(rec.value("obs_value_reg_addr").toString());
    m_ui->edtErrValueRegAddr->setText(rec.value("err_value_reg_addr").toString());
    m_ui->edtInterlockRegAddr->setText(rec.value("interlock_reg_addr").toString());
    m_ui->spbInterlockStatusBit->setValue(rec.value("interlock_status_bit").toInt());
    m_ui->edtBypassRegAddr->setText(rec.value("bypass_reg_addr").toString());
    m_ui->spbBypassBit->setValue(rec.value("bypass_bit").toInt());
    m_ui->edtInterlockResetRegAddr->setText(rec.value("interlock_reset_reg_addr").toString());
    m_ui->spbResetBit->setValue(rec.value("reset_bit").toInt());
    m_ui->edtMinThreshRegAddr->setText(rec.value("min_threshold_reg_addr").toString());
    m_ui->edtMaxThreshRegAddr->setText(rec.value("max_threshold_reg_addr").toString());
}

void AdcConfigPage::clearEditor()
{
    m_ui->lblParameterId->setText(QLatin1String("-"));
    m_ui->spbSequenceNo->setValue(1);
    m_ui->edtParameterName->clear();
    m_ui->edtUnit->clear();
    m_ui->dspMinimum->setValue(0.0);
    m_ui->dspMaximum->setValue(0.0);
    m_ui->edtEuExpression->clear();
    m_ui->edtObsValueRegAddr->setText(QLatin1String("0000"));
    m_ui->edtErrValueRegAddr->setText(QLatin1String("0000"));
    m_ui->edtInterlockRegAddr->setText(QLatin1String("0000"));
    m_ui->spbInterlockStatusBit->setValue(1);
    m_ui->edtBypassRegAddr->setText(QLatin1String("0000"));
    m_ui->spbBypassBit->setValue(1);
    m_ui->edtInterlockResetRegAddr->setText(QLatin1String("0000"));
    m_ui->spbResetBit->setValue(1);
    m_ui->edtMinThreshRegAddr->setText(QLatin1String("0000"));
    m_ui->edtMaxThreshRegAddr->setText(QLatin1String("0000"));
}

bool AdcConfigPage::validateRecord()
{
    bool valid = true;

    /* parameter_name mandatory */
    const bool nameOk = !m_ui->edtParameterName->text().trimmed().isEmpty();
    setFieldError(m_ui->edtParameterName, !nameOk);
    if (!nameOk) { valid = false; }

    /* minimum <= maximum */
    const bool rangeOk = (m_ui->dspMinimum->value() <= m_ui->dspMaximum->value());
    setFieldError(m_ui->dspMinimum, !rangeOk);
    setFieldError(m_ui->dspMaximum, !rangeOk);
    if (!rangeOk) { valid = false; }

    /* HEX(4) fields must be exactly 4 characters */
    QLineEdit * const hexEdits[] = {
        m_ui->edtObsValueRegAddr, m_ui->edtErrValueRegAddr,
        m_ui->edtInterlockRegAddr, m_ui->edtBypassRegAddr,
        m_ui->edtInterlockResetRegAddr,
        m_ui->edtMinThreshRegAddr, m_ui->edtMaxThreshRegAddr
    };
    static constexpr int HEX_COUNT = 7;
    for (int i = 0; i < HEX_COUNT; ++i) {
        const bool hexOk = (hexEdits[i]->text().length() == 4);
        setFieldError(hexEdits[i], !hexOk);
        if (!hexOk) { valid = false; }
    }

    /* sequence_no must be unique within the table */
    const int seqNo = m_ui->spbSequenceNo->value();
    bool seqDup = false;
    if (m_model != nullptr) {
        for (int i = 0; i < m_model->rowCount(); ++i) {
            if (i != m_currentRow &&
                m_model->record(i).value("sequence_no").toInt() == seqNo) {
                seqDup = true;
                break;
            }
        }
    }
    setFieldError(m_ui->spbSequenceNo, seqDup);
    if (seqDup) { valid = false; }

    if (!valid) {
        QMessageBox::warning(this, QLatin1String("Validation Error"),
            QLatin1String("Please correct the highlighted fields before saving."));
    }
    return valid;
}

void AdcConfigPage::setFieldError(QWidget *widget, bool hasError)
{
    widget->setStyleSheet(hasError
        ? QLatin1String("background-color: #ffe0e0;")
        : QString());
}

/* ------------------------------------------------------------------ */
/* Private slots                                                       */
/* ------------------------------------------------------------------ */

void AdcConfigPage::onSelectionChanged(const QModelIndex &current,
                                       const QModelIndex &)
{
    m_currentRow = current.isValid() ? current.row() : -1;
    populateEditor(m_currentRow);
}

void AdcConfigPage::onAddClicked()
{
    if (!ConfigDatabase::isOpen()) { return; }

    const std::string un = m_username.toStdString();
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    if (!q.exec(QLatin1String(
        "INSERT INTO config_adc "
        "(sequence_no,parameter_name,unit,minimum,maximum,eu_expression,"
        " obs_value_reg_addr,err_value_reg_addr,interlock_reg_addr,"
        " interlock_status_bit,bypass_reg_addr,bypass_bit,"
        " interlock_reset_reg_addr,reset_bit,"
        " min_threshold_reg_addr,max_threshold_reg_addr) "
        "VALUES (1,'','',0.0,0.0,'x','0000','0000','0000',1,'0000',1,'0000',1,'0000','0000')"))) {
        LogError("Database", "AdcConfigPage::onAddClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Add Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to add new parameter."));
        return;
    }
    LogAction(un.c_str(), "Administrator", "Add Parameter", "SUCCESS");
    const int newId = q.lastInsertId().toInt();
    m_model->select();
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->record(i).value("parameter_id").toInt() == newId) {
            const QModelIndex idx = m_model->index(i, 0);
            m_ui->tblParameters->setCurrentIndex(idx);
            m_ui->tblParameters->scrollTo(idx);
            break;
        }
    }
}

void AdcConfigPage::onDeleteClicked()
{
    if (m_currentRow < 0 || m_model == nullptr) { return; }

    const QSqlRecord rec = m_model->record(m_currentRow);
    const int paramId    = rec.value("parameter_id").toInt();
    const QString name   = rec.value("parameter_name").toString();

    if (QMessageBox::question(this, QLatin1String("Confirm Delete"),
            QString("Delete '%1' (ID: %2)?").arg(name).arg(paramId))
        != QMessageBox::Yes) { return; }

    const std::string un = m_username.toStdString();
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    q.prepare(QLatin1String("DELETE FROM config_adc WHERE parameter_id=?"));
    q.addBindValue(paramId);
    if (!q.exec()) {
        LogError("Database", "AdcConfigPage::onDeleteClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Delete Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to delete parameter."));
        return;
    }
    LogAction(un.c_str(), "Administrator", "Delete Parameter", "SUCCESS");
    m_model->select();
    m_currentRow = -1;
    clearEditor();
}

void AdcConfigPage::onDuplicateClicked()
{
    if (m_currentRow < 0 || m_model == nullptr) { return; }

    const QSqlRecord rec  = m_model->record(m_currentRow);
    const QString baseName = rec.value("parameter_name").toString();
    static constexpr int SUFFIX_LEN = 3; /* "_cp" */
    const QString copiedName =
        baseName.left(20 - SUFFIX_LEN) + QLatin1String("_cp");

    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    q.prepare(QLatin1String(
        "INSERT INTO config_adc "
        "(sequence_no,parameter_name,unit,minimum,maximum,eu_expression,"
        " obs_value_reg_addr,err_value_reg_addr,interlock_reg_addr,"
        " interlock_status_bit,bypass_reg_addr,bypass_bit,"
        " interlock_reset_reg_addr,reset_bit,"
        " min_threshold_reg_addr,max_threshold_reg_addr) "
        "VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(1);
    q.addBindValue(copiedName);
    q.addBindValue(rec.value("unit"));
    q.addBindValue(rec.value("minimum"));
    q.addBindValue(rec.value("maximum"));
    q.addBindValue(rec.value("eu_expression"));
    q.addBindValue(rec.value("obs_value_reg_addr"));
    q.addBindValue(rec.value("err_value_reg_addr"));
    q.addBindValue(rec.value("interlock_reg_addr"));
    q.addBindValue(rec.value("interlock_status_bit"));
    q.addBindValue(rec.value("bypass_reg_addr"));
    q.addBindValue(rec.value("bypass_bit"));
    q.addBindValue(rec.value("interlock_reset_reg_addr"));
    q.addBindValue(rec.value("reset_bit"));
    q.addBindValue(rec.value("min_threshold_reg_addr"));
    q.addBindValue(rec.value("max_threshold_reg_addr"));

    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "AdcConfigPage::onDuplicateClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Duplicate Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to duplicate parameter."));
        return;
    }
    LogAction(un.c_str(), "Administrator", "Duplicate Parameter", "SUCCESS");
    const int newId = q.lastInsertId().toInt();
    m_model->select();
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->record(i).value("parameter_id").toInt() == newId) {
            const QModelIndex idx = m_model->index(i, 0);
            m_ui->tblParameters->setCurrentIndex(idx);
            m_ui->tblParameters->scrollTo(idx);
            break;
        }
    }
}

void AdcConfigPage::onSaveClicked()
{
    if (m_currentRow < 0) {
        QMessageBox::information(this, QLatin1String("Save"),
            QLatin1String("No parameter selected."));
        return;
    }
    if (!validateRecord()) { return; }

    const int paramId = m_ui->lblParameterId->text().toInt();

    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    q.prepare(QLatin1String(
        "UPDATE config_adc SET "
        "sequence_no=?,parameter_name=?,unit=?,minimum=?,maximum=?,eu_expression=?,"
        "obs_value_reg_addr=?,err_value_reg_addr=?,interlock_reg_addr=?,"
        "interlock_status_bit=?,bypass_reg_addr=?,bypass_bit=?,"
        "interlock_reset_reg_addr=?,reset_bit=?,"
        "min_threshold_reg_addr=?,max_threshold_reg_addr=? "
        "WHERE parameter_id=?"));
    q.addBindValue(m_ui->spbSequenceNo->value());
    q.addBindValue(m_ui->edtParameterName->text().trimmed());
    q.addBindValue(m_ui->edtUnit->text());
    q.addBindValue(m_ui->dspMinimum->value());
    q.addBindValue(m_ui->dspMaximum->value());
    q.addBindValue(m_ui->edtEuExpression->text());
    q.addBindValue(m_ui->edtObsValueRegAddr->text().toUpper());
    q.addBindValue(m_ui->edtErrValueRegAddr->text().toUpper());
    q.addBindValue(m_ui->edtInterlockRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbInterlockStatusBit->value());
    q.addBindValue(m_ui->edtBypassRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbBypassBit->value());
    q.addBindValue(m_ui->edtInterlockResetRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbResetBit->value());
    q.addBindValue(m_ui->edtMinThreshRegAddr->text().toUpper());
    q.addBindValue(m_ui->edtMaxThreshRegAddr->text().toUpper());
    q.addBindValue(paramId);

    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "AdcConfigPage::onSaveClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Save Configuration", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to save parameter."));
        return;
    }
    LogAction(un.c_str(), "Administrator", "Save Configuration", "SUCCESS");

    m_model->select();
    /* Re-select the same record after model reload. */
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->record(i).value("parameter_id").toInt() == paramId) {
            m_currentRow = i;
            m_ui->tblParameters->setCurrentIndex(m_model->index(i, 0));
            populateEditor(m_currentRow);
            break;
        }
    }
    QMessageBox::information(this, QLatin1String("Save"),
        QLatin1String("Parameter saved successfully."));
}

void AdcConfigPage::onLoadClicked()
{
    const QString path = QFileDialog::getOpenFileName(this,
        QLatin1String("Load Configuration Database"),
        QString(),
        QLatin1String("Configuration Files (*.cfg);;All Files (*)"));
    if (!path.isEmpty()) {
        emit sigLoadRequested(path);
    }
}
