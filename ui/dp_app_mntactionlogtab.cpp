/**
 * @file dp_app_mntactionlogtab.cpp
 * @brief Maintenance panel — Action Log browser tab implementation.
 */

#include "dp_app_mntactionlogtab.h"
#include "ui_dp_app_mntactionlogtab.h"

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

MntActionLogTab::MntActionLogTab(QWidget *parent)
    : QWidget(parent)
    , m_ui(new Ui::MntActionLogTab)
{
    m_ui->setupUi(this);

    /* Timestamp and status columns are auto-sized; module and action stretch. */
    m_ui->tblActionLog->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::ResizeToContents);
    m_ui->tblActionLog->horizontalHeader()->setSectionResizeMode(
        1, QHeaderView::ResizeToContents);
    m_ui->tblActionLog->horizontalHeader()->setSectionResizeMode(
        2, QHeaderView::ResizeToContents);
    m_ui->tblActionLog->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::Stretch);
    m_ui->tblActionLog->horizontalHeader()->setSectionResizeMode(
        4, QHeaderView::ResizeToContents);
    m_ui->tblActionLog->verticalHeader()->setDefaultSectionSize(22);
    m_ui->tblActionLog->verticalHeader()->hide();

    connect(m_ui->btnBrowseAction, &QPushButton::clicked,
            this, &MntActionLogTab::onBrowseActionClicked);
    connect(m_ui->lstActionFiles, &QListWidget::currentRowChanged,
            this, &MntActionLogTab::onActionFileSelected);

    /* Default to today's reports directory. */
    const QString appDir  = QCoreApplication::applicationDirPath();
    const QString dateStr = QDate::currentDate().toString(
        QLatin1String("yyyy-MM-dd"));
    buildFileList(appDir + QLatin1String("/Reports/") + dateStr);
}

MntActionLogTab::~MntActionLogTab()
{
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Private slots                                                       */
/* ------------------------------------------------------------------ */

void MntActionLogTab::onBrowseActionClicked()
{
    const QString dir = QFileDialog::getExistingDirectory(
        this,
        QLatin1String("Select Action Log Directory"),
        m_currentDir);
    if (!dir.isEmpty()) {
        buildFileList(dir);
    }
}

void MntActionLogTab::onActionFileSelected(int index)
{
    if (index < 0) { return; }

    const QListWidgetItem *listItem = m_ui->lstActionFiles->item(index);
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

    m_ui->tblActionLog->setRowCount(0);
    m_ui->tblActionLog->setRowCount(rows.size());

    for (int r = 0; r < rows.size(); ++r) {
        const QStringList &parts = rows.at(r);
        const int cols = qMin(parts.size(), 5);
        for (int c = 0; c < cols; ++c) {
            QTableWidgetItem *item = new QTableWidgetItem(parts.at(c));
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            m_ui->tblActionLog->setItem(r, c, item);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void MntActionLogTab::buildFileList(const QString &dir)
{
    m_currentDir = dir;
    m_ui->lblActionDir->setText(dir);
    m_ui->lstActionFiles->clear();
    m_ui->tblActionLog->setRowCount(0);

    QDir d(dir);
    if (!d.exists()) { return; }

    QStringList files = d.entryList(
        QStringList() << QLatin1String("*_actions_*.log"),
        QDir::Files,
        QDir::Name);

    /* Sort descending (newest filename first). */
    std::sort(files.begin(), files.end());
    std::reverse(files.begin(), files.end());

    for (const QString &f : files) {
        m_ui->lstActionFiles->addItem(f);
    }
}
