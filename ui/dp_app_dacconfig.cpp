/**
 * @file dp_app_dacconfig.cpp
 * @brief DAC Configuration tab implementation.
 */

#include "dp_app_dacconfig.h"
#include "ui_dp_app_dacconfig.h"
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

static const char * const TABLE_NAME = "config_dac";

DacConfigPage::DacConfigPage(const QString &username, QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::DacConfigPage)
    , m_model(nullptr)
    , m_currentRow(-1)
    , m_username(username)
{
    m_ui->setupUi(this);
    setupHexValidators();
    clearEditor();

    connect(m_ui->btnAdd,       &QPushButton::clicked, this, &DacConfigPage::onAddClicked);
    connect(m_ui->btnDelete,    &QPushButton::clicked, this, &DacConfigPage::onDeleteClicked);
    connect(m_ui->btnDuplicate, &QPushButton::clicked, this, &DacConfigPage::onDuplicateClicked);
    connect(m_ui->btnSave,      &QPushButton::clicked, this, &DacConfigPage::onSaveClicked);
    connect(m_ui->btnLoad,      &QPushButton::clicked, this, &DacConfigPage::onLoadClicked);
}

DacConfigPage::~DacConfigPage()
{
    delete m_ui;
}

void DacConfigPage::detachDatabase()
{
    if (m_model == nullptr) { return; }
    if (m_ui->tblParameters->selectionModel() != nullptr) {
        disconnect(m_ui->tblParameters->selectionModel(),
                   &QItemSelectionModel::currentRowChanged,
                   this, &DacConfigPage::onSelectionChanged);
    }
    m_ui->tblParameters->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
    clearEditor();
}

void DacConfigPage::refreshFromDatabase()
{
    if (!ConfigDatabase::isOpen()) { return; }

    if (m_model != nullptr) {
        if (m_ui->tblParameters->selectionModel() != nullptr) {
            disconnect(m_ui->tblParameters->selectionModel(),
                       &QItemSelectionModel::currentRowChanged,
                       this, &DacConfigPage::onSelectionChanged);
        }
        m_ui->tblParameters->setModel(nullptr);
        delete m_model;
        m_model = nullptr;
    }

    m_model = new QSqlTableModel(
        this, QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME)));
    m_model->setTable(QLatin1String(TABLE_NAME));
    m_model->setSort(1, Qt::AscendingOrder);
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

    for (int col = 3; col < m_model->columnCount(); ++col) {
        m_ui->tblParameters->hideColumn(col);
    }

    connect(m_ui->tblParameters->selectionModel(),
            &QItemSelectionModel::currentRowChanged,
            this, &DacConfigPage::onSelectionChanged);

    m_currentRow = -1;
    clearEditor();
}

void DacConfigPage::setupHexValidators()
{
    QRegularExpressionValidator *v = new QRegularExpressionValidator(
        QRegularExpression(QLatin1String("[0-9A-Fa-f]{0,4}")), this);

    QLineEdit * const hexEdits[] = {
        m_ui->edtSetValueRegAddr,
        m_ui->edtDacEnableRegAddr
    };
    static constexpr int HEX_COUNT = 2;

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

void DacConfigPage::populateEditor(int row)
{
    if (row < 0 || m_model == nullptr || row >= m_model->rowCount()) {
        clearEditor(); return;
    }
    const QSqlRecord rec = m_model->record(row);
    m_ui->lblParameterId->setText(rec.value("parameter_id").toString());
    m_ui->spbSequenceNo->setValue(rec.value("sequence_no").toInt());
    m_ui->edtParameterName->setText(rec.value("parameter_name").toString());
    m_ui->edtUnit->setText(rec.value("unit").toString());
    m_ui->dspMinimum->setValue(rec.value("minimum").toDouble());
    m_ui->dspMaximum->setValue(rec.value("maximum").toDouble());
    m_ui->edtEuExpression->setText(rec.value("eu_expression").toString());
    m_ui->edtSetValueRegAddr->setText(rec.value("set_value_reg_addr").toString());
    m_ui->edtDacEnableRegAddr->setText(rec.value("dac_enable_reg_addr").toString());
    m_ui->spbDacEnableBit->setValue(rec.value("dac_enable_bit").toInt());
}

void DacConfigPage::clearEditor()
{
    m_ui->lblParameterId->setText(QLatin1String("-"));
    m_ui->spbSequenceNo->setValue(1);
    m_ui->edtParameterName->clear();
    m_ui->edtUnit->clear();
    m_ui->dspMinimum->setValue(0.0);
    m_ui->dspMaximum->setValue(0.0);
    m_ui->edtEuExpression->clear();
    m_ui->edtSetValueRegAddr->setText(QLatin1String("0000"));
    m_ui->edtDacEnableRegAddr->setText(QLatin1String("0000"));
    m_ui->spbDacEnableBit->setValue(1);
}

bool DacConfigPage::validateRecord()
{
    bool valid = true;

    const bool nameOk = !m_ui->edtParameterName->text().trimmed().isEmpty();
    setFieldError(m_ui->edtParameterName, !nameOk);
    if (!nameOk) { valid = false; }

    const bool rangeOk = (m_ui->dspMinimum->value() <= m_ui->dspMaximum->value());
    setFieldError(m_ui->dspMinimum, !rangeOk);
    setFieldError(m_ui->dspMaximum, !rangeOk);
    if (!rangeOk) { valid = false; }

    QLineEdit * const hexEdits[] = {
        m_ui->edtSetValueRegAddr, m_ui->edtDacEnableRegAddr
    };
    static constexpr int HEX_COUNT = 2;
    for (int i = 0; i < HEX_COUNT; ++i) {
        const bool hexOk = (hexEdits[i]->text().length() == 4);
        setFieldError(hexEdits[i], !hexOk);
        if (!hexOk) { valid = false; }
    }

    const int seqNo = m_ui->spbSequenceNo->value();
    bool seqDup = false;
    if (m_model != nullptr) {
        for (int i = 0; i < m_model->rowCount(); ++i) {
            if (i != m_currentRow &&
                m_model->record(i).value("sequence_no").toInt() == seqNo) {
                seqDup = true; break;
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

void DacConfigPage::setFieldError(QWidget *widget, bool hasError)
{
    widget->setStyleSheet(hasError
        ? QLatin1String("background-color: #ffe0e0;") : QString());
}

void DacConfigPage::onSelectionChanged(const QModelIndex &current, const QModelIndex &)
{
    m_currentRow = current.isValid() ? current.row() : -1;
    populateEditor(m_currentRow);
}

void DacConfigPage::onAddClicked()
{
    if (!ConfigDatabase::isOpen()) { return; }
    const std::string un = m_username.toStdString();
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    if (!q.exec(QLatin1String(
        "INSERT INTO config_dac "
        "(sequence_no,parameter_name,unit,minimum,maximum,eu_expression,"
        " set_value_reg_addr,dac_enable_reg_addr,dac_enable_bit) "
        "VALUES (1,'','',0.0,0.0,'x','0000','0000',1)"))) {
        LogError("Database", "DacConfigPage::onAddClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Add Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to add new parameter.")); return;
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

void DacConfigPage::onDeleteClicked()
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
    q.prepare(QLatin1String("DELETE FROM config_dac WHERE parameter_id=?"));
    q.addBindValue(paramId);
    if (!q.exec()) {
        LogError("Database", "DacConfigPage::onDeleteClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Delete Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to delete parameter.")); return;
    }
    LogAction(un.c_str(), "Administrator", "Delete Parameter", "SUCCESS");
    m_model->select();
    m_currentRow = -1;
    clearEditor();
}

void DacConfigPage::onDuplicateClicked()
{
    if (m_currentRow < 0 || m_model == nullptr) { return; }
    const QSqlRecord rec = m_model->record(m_currentRow);
    static constexpr int SUFFIX_LEN = 3;
    const QString copiedName =
        rec.value("parameter_name").toString().left(20 - SUFFIX_LEN)
        + QLatin1String("_cp");
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    q.prepare(QLatin1String(
        "INSERT INTO config_dac "
        "(sequence_no,parameter_name,unit,minimum,maximum,eu_expression,"
        " set_value_reg_addr,dac_enable_reg_addr,dac_enable_bit) "
        "VALUES (?,?,?,?,?,?,?,?,?)"));
    q.addBindValue(1);
    q.addBindValue(copiedName);
    q.addBindValue(rec.value("unit"));
    q.addBindValue(rec.value("minimum"));
    q.addBindValue(rec.value("maximum"));
    q.addBindValue(rec.value("eu_expression"));
    q.addBindValue(rec.value("set_value_reg_addr"));
    q.addBindValue(rec.value("dac_enable_reg_addr"));
    q.addBindValue(rec.value("dac_enable_bit"));
    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "DacConfigPage::onDuplicateClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Duplicate Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to duplicate parameter.")); return;
    }
    LogAction(un.c_str(), "Administrator", "Duplicate Parameter", "SUCCESS");
    const int newId = q.lastInsertId().toInt();
    m_model->select();
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->record(i).value("parameter_id").toInt() == newId) {
            const QModelIndex idx = m_model->index(i, 0);
            m_ui->tblParameters->setCurrentIndex(idx);
            m_ui->tblParameters->scrollTo(idx); break;
        }
    }
}

void DacConfigPage::onSaveClicked()
{
    if (m_currentRow < 0) {
        QMessageBox::information(this, QLatin1String("Save"),
            QLatin1String("No parameter selected.")); return;
    }
    if (!validateRecord()) { return; }
    const int paramId = m_ui->lblParameterId->text().toInt();
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    q.prepare(QLatin1String(
        "UPDATE config_dac SET "
        "sequence_no=?,parameter_name=?,unit=?,minimum=?,maximum=?,eu_expression=?,"
        "set_value_reg_addr=?,dac_enable_reg_addr=?,dac_enable_bit=? "
        "WHERE parameter_id=?"));
    q.addBindValue(m_ui->spbSequenceNo->value());
    q.addBindValue(m_ui->edtParameterName->text().trimmed());
    q.addBindValue(m_ui->edtUnit->text());
    q.addBindValue(m_ui->dspMinimum->value());
    q.addBindValue(m_ui->dspMaximum->value());
    q.addBindValue(m_ui->edtEuExpression->text());
    q.addBindValue(m_ui->edtSetValueRegAddr->text().toUpper());
    q.addBindValue(m_ui->edtDacEnableRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbDacEnableBit->value());
    q.addBindValue(paramId);
    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "DacConfigPage::onSaveClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Save Configuration", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to save parameter.")); return;
    }
    LogAction(un.c_str(), "Administrator", "Save Configuration", "SUCCESS");
    m_model->select();
    for (int i = 0; i < m_model->rowCount(); ++i) {
        if (m_model->record(i).value("parameter_id").toInt() == paramId) {
            m_currentRow = i;
            m_ui->tblParameters->setCurrentIndex(m_model->index(i, 0));
            populateEditor(m_currentRow); break;
        }
    }
    QMessageBox::information(this, QLatin1String("Save"),
        QLatin1String("Parameter saved successfully."));
}

void DacConfigPage::onLoadClicked()
{
    const QString path = QFileDialog::getOpenFileName(this,
        QLatin1String("Load Configuration Database"), QString(),
        QLatin1String("Configuration Files (*.cfg);;All Files (*)"));
    if (!path.isEmpty()) { emit sigLoadRequested(path); }
}
