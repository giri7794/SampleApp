/**
 * @file dp_app_discreteout.cpp
 * @brief Discrete Output Configuration tab implementation.
 */

#include "dp_app_discreteout.h"
#include "ui_dp_app_discreteout.h"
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

static const char * const TABLE_NAME = "config_discrete_out";

DiscreteOutPage::DiscreteOutPage(const QString &username, QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::DiscreteOutPage)
    , m_model(nullptr)
    , m_currentRow(-1)
    , m_username(username)
{
    m_ui->setupUi(this);
    setupHexValidators();
    clearEditor();

    connect(m_ui->btnAdd,       &QPushButton::clicked, this, &DiscreteOutPage::onAddClicked);
    connect(m_ui->btnDelete,    &QPushButton::clicked, this, &DiscreteOutPage::onDeleteClicked);
    connect(m_ui->btnDuplicate, &QPushButton::clicked, this, &DiscreteOutPage::onDuplicateClicked);
    connect(m_ui->btnSave,      &QPushButton::clicked, this, &DiscreteOutPage::onSaveClicked);
    connect(m_ui->btnLoad,      &QPushButton::clicked, this, &DiscreteOutPage::onLoadClicked);
}

DiscreteOutPage::~DiscreteOutPage()
{
    delete m_ui;
}

void DiscreteOutPage::detachDatabase()
{
    if (m_model == nullptr) { return; }
    if (m_ui->tblParameters->selectionModel() != nullptr) {
        disconnect(m_ui->tblParameters->selectionModel(),
                   &QItemSelectionModel::currentRowChanged,
                   this, &DiscreteOutPage::onSelectionChanged);
    }
    m_ui->tblParameters->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
    clearEditor();
}

void DiscreteOutPage::refreshFromDatabase()
{
    if (!ConfigDatabase::isOpen()) { return; }

    if (m_model != nullptr) {
        if (m_ui->tblParameters->selectionModel() != nullptr) {
            disconnect(m_ui->tblParameters->selectionModel(),
                       &QItemSelectionModel::currentRowChanged,
                       this, &DiscreteOutPage::onSelectionChanged);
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
            this, &DiscreteOutPage::onSelectionChanged);

    m_currentRow = -1;
    clearEditor();
}

void DiscreteOutPage::setupHexValidators()
{
    QRegularExpressionValidator *v = new QRegularExpressionValidator(
        QRegularExpression(QLatin1String("[0-9A-Fa-f]{0,4}")), this);

    QLineEdit * const hexEdits[] = {
        m_ui->edtEnableRegAddr,
        m_ui->edtStatusRegAddr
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

void DiscreteOutPage::populateEditor(int row)
{
    if (row < 0 || m_model == nullptr || row >= m_model->rowCount()) {
        clearEditor(); return;
    }
    const QSqlRecord rec = m_model->record(row);
    m_ui->lblParameterId->setText(rec.value("parameter_id").toString());
    m_ui->spbSequenceNo->setValue(rec.value("sequence_no").toInt());
    m_ui->edtParameterName->setText(rec.value("parameter_name").toString());
    m_ui->edtEnableRegAddr->setText(rec.value("enable_reg_addr").toString());
    m_ui->spbEnableBit->setValue(rec.value("enable_bit").toInt());
    m_ui->edtStatusRegAddr->setText(rec.value("status_reg_addr").toString());
    m_ui->spbStatusBit->setValue(rec.value("status_bit").toInt());
}

void DiscreteOutPage::clearEditor()
{
    m_ui->lblParameterId->setText(QLatin1String("-"));
    m_ui->spbSequenceNo->setValue(1);
    m_ui->edtParameterName->clear();
    m_ui->edtEnableRegAddr->setText(QLatin1String("0000"));
    m_ui->spbEnableBit->setValue(1);
    m_ui->edtStatusRegAddr->setText(QLatin1String("0000"));
    m_ui->spbStatusBit->setValue(1);
}

bool DiscreteOutPage::validateRecord()
{
    bool valid = true;

    const bool nameOk = !m_ui->edtParameterName->text().trimmed().isEmpty();
    setFieldError(m_ui->edtParameterName, !nameOk);
    if (!nameOk) { valid = false; }

    QLineEdit * const hexEdits[] = {
        m_ui->edtEnableRegAddr,
        m_ui->edtStatusRegAddr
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

void DiscreteOutPage::setFieldError(QWidget *widget, bool hasError)
{
    widget->setStyleSheet(hasError
        ? QLatin1String("background-color: #ffe0e0;") : QString());
}

void DiscreteOutPage::onSelectionChanged(const QModelIndex &current, const QModelIndex &)
{
    m_currentRow = current.isValid() ? current.row() : -1;
    populateEditor(m_currentRow);
}

void DiscreteOutPage::onAddClicked()
{
    if (!ConfigDatabase::isOpen()) { return; }
    const std::string un = m_username.toStdString();
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    if (!q.exec(QLatin1String(
        "INSERT INTO config_discrete_out "
        "(sequence_no,parameter_name,enable_reg_addr,enable_bit,status_reg_addr,status_bit) "
        "VALUES (1,'','0000',1,'0000',1)"))) {
        LogError("Database", "DiscreteOutPage::onAddClicked", ERR_FAILURE);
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

void DiscreteOutPage::onDeleteClicked()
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
    q.prepare(QLatin1String("DELETE FROM config_discrete_out WHERE parameter_id=?"));
    q.addBindValue(paramId);
    if (!q.exec()) {
        LogError("Database", "DiscreteOutPage::onDeleteClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Delete Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to delete parameter.")); return;
    }
    LogAction(un.c_str(), "Administrator", "Delete Parameter", "SUCCESS");
    m_model->select();
    m_currentRow = -1;
    clearEditor();
}

void DiscreteOutPage::onDuplicateClicked()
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
        "INSERT INTO config_discrete_out "
        "(sequence_no,parameter_name,enable_reg_addr,enable_bit,status_reg_addr,status_bit) "
        "VALUES (?,?,?,?,?,?)"));
    q.addBindValue(1);
    q.addBindValue(copiedName);
    q.addBindValue(rec.value("enable_reg_addr"));
    q.addBindValue(rec.value("enable_bit"));
    q.addBindValue(rec.value("status_reg_addr"));
    q.addBindValue(rec.value("status_bit"));
    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "DiscreteOutPage::onDuplicateClicked", ERR_FAILURE);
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

void DiscreteOutPage::onSaveClicked()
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
        "UPDATE config_discrete_out SET "
        "sequence_no=?,parameter_name=?,enable_reg_addr=?,enable_bit=?,"
        "status_reg_addr=?,status_bit=? "
        "WHERE parameter_id=?"));
    q.addBindValue(m_ui->spbSequenceNo->value());
    q.addBindValue(m_ui->edtParameterName->text().trimmed());
    q.addBindValue(m_ui->edtEnableRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbEnableBit->value());
    q.addBindValue(m_ui->edtStatusRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbStatusBit->value());
    q.addBindValue(paramId);
    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "DiscreteOutPage::onSaveClicked", ERR_FAILURE);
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

void DiscreteOutPage::onLoadClicked()
{
    const QString path = QFileDialog::getOpenFileName(this,
        QLatin1String("Load Configuration Database"), QString(),
        QLatin1String("Configuration Files (*.cfg);;All Files (*)"));
    if (!path.isEmpty()) { emit sigLoadRequested(path); }
}
