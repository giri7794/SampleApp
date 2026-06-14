/**
 * @file dp_app_mnterrorlogtab.cpp
 * @brief Maintenance panel — Error Log browser tab implementation.
 */

#include "dp_app_mnterrorlogtab.h"
#include "ui_dp_app_mnterrorlogtab.h"

#include <QCoreApplication>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QListWidgetItem>
#include <QTableWidgetItem>
#include <QTextStream>

#include <algorithm>

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

MntErrorLogTab::MntErrorLogTab(QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::MntErrorLogTab)
{
    m_ui->setupUi(this);

    /* Configure the table: timestamp + module columns are auto-sized,
       function + return-value columns stretch. */
    m_ui->tblErrorLog->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    m_ui->tblErrorLog->horizontalHeader()->setSectionResizeMode(
        1, QHeaderView::ResizeToContents);
    m_ui->tblErrorLog->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::Stretch);
    m_ui->tblErrorLog->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::ResizeToContents);
    m_ui->tblErrorLog->verticalHeader()->setDefaultSectionSize(22);
    m_ui->tblErrorLog->verticalHeader()->hide();

    connect(m_ui->btnBrowseError, &QPushButton::clicked,
            this, &MntErrorLogTab::onBrowseErrorClicked);
    connect(m_ui->lstErrorFiles, &QListWidget::currentRowChanged,
            this, &MntErrorLogTab::onErrorFileSelected);

    /* Default to today's reports directory. */
    const QString appDir  = QCoreApplication::applicationDirPath();
    const QString dateStr = QDate::currentDate().toString(
        QLatin1String("yyyy-MM-dd"));
    buildFileList(appDir + QLatin1String("/Reports/") + dateStr);
}

MntErrorLogTab::~MntErrorLogTab()
{
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Private slots                                                       */
/* ------------------------------------------------------------------ */

void MntErrorLogTab::onBrowseErrorClicked()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this,
        QLatin1String("Select Error Log Directory"),
        m_currentDir);
    if (!dir.isEmpty()) {
        buildFileList(dir);
    }
}

void MntErrorLogTab::onErrorFileSelected(int index)
{
    if (index < 0) { return; }

    const QListWidgetItem *listItem = m_ui->lstErrorFiles->item(index);
    if (!listItem) { return; }

    const QString filePath =
        m_currentDir + QLatin1Char('/') + listItem->text();

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) { return; }

    QVector<QStringList> rows;
    QTextStream in(&file);
    while (!in.atEnd()) {
        const QString line = in.readLine().trimmed();
        if (!line.isEmpty()) {
            rows.append(line.split(QLatin1Char(';')));
        }
    }
    file.close();

    /* Newest entries first. */
    std::reverse(rows.begin(), rows.end());

    m_ui->tblErrorLog->setRowCount(0);
    m_ui->tblErrorLog->setRowCount(rows.size());

    for (int r = 0; r < rows.size(); ++r) {
        const QStringList &parts = rows.at(r);
        const int cols = qMin(parts.size(), 4);
        for (int c = 0; c < cols; ++c) {
            QTableWidgetItem *item = new QTableWidgetItem(parts.at(c));
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            m_ui->tblErrorLog->setItem(r, c, item);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void MntErrorLogTab::buildFileList(const QString &dir)
{
    m_currentDir = dir;
    m_ui->lblErrorDir->setText(dir);
    m_ui->lstErrorFiles->clear();
    m_ui->tblErrorLog->setRowCount(0);

    QDir d(dir);
    if (!d.exists()) { return; }

    QStringList files = d.entryList(
        QStringList() << QLatin1String("*_error_*.log"),
        QDir::Files,
        QDir::Name);

    /* Sort descending (newest filename first). */
    std::sort(files.begin(), files.end());
    std::reverse(files.begin(), files.end());

    for (const QString &f : files) {
        m_ui->lstErrorFiles->addItem(f);
    }
}
