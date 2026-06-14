/**
 * @file dp_app_discretein.cpp
 * @brief Discrete Input Configuration tab implementation.
 */

#include "dp_app_discretein.h"
#include "ui_dp_app_discretein.h"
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

static const char * const TABLE_NAME = "config_discrete_in";

DiscreteInPage::DiscreteInPage(const QString &username, QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::DiscreteInPage)
    , m_model(nullptr)
    , m_currentRow(-1)
    , m_username(username)
{
    m_ui->setupUi(this);
    setupHexValidators();
    clearEditor();

    connect(m_ui->btnAdd,       &QPushButton::clicked, this, &DiscreteInPage::onAddClicked);
    connect(m_ui->btnDelete,    &QPushButton::clicked, this, &DiscreteInPage::onDeleteClicked);
    connect(m_ui->btnDuplicate, &QPushButton::clicked, this, &DiscreteInPage::onDuplicateClicked);
    connect(m_ui->btnSave,      &QPushButton::clicked, this, &DiscreteInPage::onSaveClicked);
    connect(m_ui->btnLoad,      &QPushButton::clicked, this, &DiscreteInPage::onLoadClicked);
}

DiscreteInPage::~DiscreteInPage()
{
    delete m_ui;
}

void DiscreteInPage::detachDatabase()
{
    if (m_model == nullptr) { return; }
    if (m_ui->tblParameters->selectionModel() != nullptr) {
        disconnect(m_ui->tblParameters->selectionModel(),
                   &QItemSelectionModel::currentRowChanged,
                   this, &DiscreteInPage::onSelectionChanged);
    }
    m_ui->tblParameters->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
    clearEditor();
}

void DiscreteInPage::refreshFromDatabase()
{
    if (!ConfigDatabase::isOpen()) { return; }

    if (m_model != nullptr) {
        if (m_ui->tblParameters->selectionModel() != nullptr) {
            disconnect(m_ui->tblParameters->selectionModel(),
                       &QItemSelectionModel::currentRowChanged,
                       this, &DiscreteInPage::onSelectionChanged);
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
            this, &DiscreteInPage::onSelectionChanged);

    m_currentRow = -1;
    clearEditor();
}

void DiscreteInPage::setupHexValidators()
{
    QRegularExpressionValidator *v = new QRegularExpressionValidator(
        QRegularExpression(QLatin1String("[0-9A-Fa-f]{0,4}")), this);

    m_ui->edtStatusRegAddr->setValidator(v);
    connect(m_ui->edtStatusRegAddr, &QLineEdit::textEdited,
            m_ui->edtStatusRegAddr, [this](const QString &text) {
        const QString upper = text.toUpper();
        if (upper != text) {
            const int cur = m_ui->edtStatusRegAddr->cursorPosition();
            m_ui->edtStatusRegAddr->setText(upper);
            m_ui->edtStatusRegAddr->setCursorPosition(cur);
        }
    });
}

void DiscreteInPage::populateEditor(int row)
{
    if (row < 0 || m_model == nullptr || row >= m_model->rowCount()) {
        clearEditor(); return;
    }
    const QSqlRecord rec = m_model->record(row);
    m_ui->lblParameterId->setText(rec.value("parameter_id").toString());
    m_ui->spbSequenceNo->setValue(rec.value("sequence_no").toInt());
    m_ui->edtParameterName->setText(rec.value("parameter_name").toString());
    m_ui->edtStatusRegAddr->setText(rec.value("status_reg_addr").toString());
    m_ui->spbStatusBit->setValue(rec.value("status_bit").toInt());
}

void DiscreteInPage::clearEditor()
{
    m_ui->lblParameterId->setText(QLatin1String("-"));
    m_ui->spbSequenceNo->setValue(1);
    m_ui->edtParameterName->clear();
    m_ui->edtStatusRegAddr->setText(QLatin1String("0000"));
    m_ui->spbStatusBit->setValue(1);
}

bool DiscreteInPage::validateRecord()
{
    bool valid = true;

    const bool nameOk = !m_ui->edtParameterName->text().trimmed().isEmpty();
    setFieldError(m_ui->edtParameterName, !nameOk);
    if (!nameOk) { valid = false; }

    const bool hexOk = (m_ui->edtStatusRegAddr->text().length() == 4);
    setFieldError(m_ui->edtStatusRegAddr, !hexOk);
    if (!hexOk) { valid = false; }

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

void DiscreteInPage::setFieldError(QWidget *widget, bool hasError)
{
    widget->setStyleSheet(hasError
        ? QLatin1String("background-color: #ffe0e0;") : QString());
}

void DiscreteInPage::onSelectionChanged(const QModelIndex &current, const QModelIndex &)
{
    m_currentRow = current.isValid() ? current.row() : -1;
    populateEditor(m_currentRow);
}

void DiscreteInPage::onAddClicked()
{
    if (!ConfigDatabase::isOpen()) { return; }
    const std::string un = m_username.toStdString();
    QSqlDatabase db = QSqlDatabase::database(QLatin1String(ConfigDatabase::CONNECTION_NAME));
    QSqlQuery q(db);
    if (!q.exec(QLatin1String(
        "INSERT INTO config_discrete_in "
        "(sequence_no,parameter_name,status_reg_addr,status_bit) "
        "VALUES (1,'','0000',1)"))) {
        LogError("Database", "DiscreteInPage::onAddClicked", ERR_FAILURE);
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

void DiscreteInPage::onDeleteClicked()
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
    q.prepare(QLatin1String("DELETE FROM config_discrete_in WHERE parameter_id=?"));
    q.addBindValue(paramId);
    if (!q.exec()) {
        LogError("Database", "DiscreteInPage::onDeleteClicked", ERR_FAILURE);
        LogAction(un.c_str(), "Administrator", "Delete Parameter", "FAILURE");
        QMessageBox::critical(this, QLatin1String("Error"),
            QLatin1String("Failed to delete parameter.")); return;
    }
    LogAction(un.c_str(), "Administrator", "Delete Parameter", "SUCCESS");
    m_model->select();
    m_currentRow = -1;
    clearEditor();
}

void DiscreteInPage::onDuplicateClicked()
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
        "INSERT INTO config_discrete_in "
        "(sequence_no,parameter_name,status_reg_addr,status_bit) "
        "VALUES (?,?,?,?)"));
    q.addBindValue(1);
    q.addBindValue(copiedName);
    q.addBindValue(rec.value("status_reg_addr"));
    q.addBindValue(rec.value("status_bit"));
    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "DiscreteInPage::onDuplicateClicked", ERR_FAILURE);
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

void DiscreteInPage::onSaveClicked()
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
        "UPDATE config_discrete_in SET "
        "sequence_no=?,parameter_name=?,status_reg_addr=?,status_bit=? "
        "WHERE parameter_id=?"));
    q.addBindValue(m_ui->spbSequenceNo->value());
    q.addBindValue(m_ui->edtParameterName->text().trimmed());
    q.addBindValue(m_ui->edtStatusRegAddr->text().toUpper());
    q.addBindValue(m_ui->spbStatusBit->value());
    q.addBindValue(paramId);
    const std::string un = m_username.toStdString();
    if (!q.exec()) {
        LogError("Database", "DiscreteInPage::onSaveClicked", ERR_FAILURE);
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

void DiscreteInPage::onLoadClicked()
{
    const QString path = QFileDialog::getOpenFileName(this,
        QLatin1String("Load Configuration Database"), QString(),
        QLatin1String("Configuration Files (*.cfg);;All Files (*)"));
    if (!path.isEmpty()) { emit sigLoadRequested(path); }
}
