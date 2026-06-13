/**
 * @file dp_app_homewindow.cpp
 * @brief Home window implementation.
 */

#include "dp_app_homewindow.h"
#include "ui_dp_app_homewindow.h"
#include "dp_app_aboutpage.h"

#include <QTimer>
#include <QDateTime>
#include <QListWidgetItem>
#include <QApplication>
#include <QStyle>

/* ------------------------------------------------------------------ */
/* Navigation table                                                    */
/* ------------------------------------------------------------------ */

namespace {

struct NavEntry {
    const char              *label;
    QStyle::StandardPixmap   icon;
    const char              *pageTitle;
};

static const NavEntry NAV_ENTRIES[] = {
    { "Configuration", QStyle::SP_FileDialogDetailedView, "Configuration" },
    { "Display",       QStyle::SP_DesktopIcon,            "Display"       },
    { "Debug",         QStyle::SP_MessageBoxWarning,      "Debug"         },
    { "About",         QStyle::SP_MessageBoxInformation,  "dp_app"        }
};

static constexpr int NAV_COUNT =
    static_cast<int>(sizeof(NAV_ENTRIES) / sizeof(NAV_ENTRIES[0]));

static constexpr int PAGE_ABOUT_INDEX = NAV_COUNT - 1; /* 3 */

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

HomeWindow::HomeWindow(const QString &username, QWidget *parent)
    : QMainWindow(parent)
    , m_ui(new Ui::HomeWindow)
    , m_aboutPage(nullptr)
    , m_timer(new QTimer(this))
    , m_username(username)
    , m_elapsedSeconds(-1) /* first onTimerTick() call brings it to 0 */
    , m_sidebarExpanded(true)
{
    m_ui->setupUi(this);

    /* Add About page as the last entry in the stacked widget (index 3). */
    m_aboutPage = new AboutPage(this);
    m_ui->stkPages->addWidget(m_aboutPage);

    setupNavigation();

    /* Footer: show authenticated user in uppercase. */
    m_ui->lblLoginUser->setText(m_username.toUpper());

    /* 1-second timer for date / time / elapsed. */
    connect(m_timer, &QTimer::timeout, this, &HomeWindow::onTimerTick);
    m_timer->start(1000);
    onTimerTick(); /* populate footer immediately without waiting 1 s */

    /* Menu button toggles sidebar. */
    connect(m_ui->btnMenu, &QPushButton::clicked,
            this, &HomeWindow::onMenuClicked);

    /* Set default page (About) before wiring navigation to avoid spurious signal). */
    m_ui->stkPages->setCurrentIndex(PAGE_ABOUT_INDEX);
    m_ui->lstNavigation->setCurrentRow(PAGE_ABOUT_INDEX);
    m_ui->lblPageHeader->setText(QLatin1String(NAV_ENTRIES[PAGE_ABOUT_INDEX].pageTitle));

    /* Wire navigation last so the setCurrentRow above does not trigger onPageChanged. */
    connect(m_ui->lstNavigation, &QListWidget::currentRowChanged,
            this, &HomeWindow::onPageChanged);
}

HomeWindow::~HomeWindow()
{
    delete m_ui;
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void HomeWindow::setupNavigation()
{
    QStyle *style = QApplication::style();

    for (int i = 0; i < NAV_COUNT; ++i) {
        QListWidgetItem *item = new QListWidgetItem(
            style->standardIcon(NAV_ENTRIES[i].icon),
            QLatin1String(NAV_ENTRIES[i].label));
        m_ui->lstNavigation->addItem(item);
    }
}

/* ------------------------------------------------------------------ */
/* Private slots                                                       */
/* ------------------------------------------------------------------ */

void HomeWindow::onMenuClicked()
{
    m_sidebarExpanded = !m_sidebarExpanded;

    const int width = m_sidebarExpanded
                      ? SIDEBAR_EXPANDED_WIDTH
                      : SIDEBAR_FOLDED_WIDTH;

    m_ui->lstNavigation->setFixedWidth(width);

    for (int i = 0; i < NAV_COUNT; ++i) {
        m_ui->lstNavigation->item(i)->setText(
            m_sidebarExpanded ? QLatin1String(NAV_ENTRIES[i].label) : QString());
    }
}

void HomeWindow::onPageChanged(int index)
{
    if (index < 0 || index >= NAV_COUNT) {
        return;
    }

    m_ui->stkPages->setCurrentIndex(index);
    m_ui->lblPageHeader->setText(QLatin1String(NAV_ENTRIES[index].pageTitle));
}

void HomeWindow::onTimerTick()
{
    const QDateTime now = QDateTime::currentDateTime();
    m_ui->lblDate->setText(now.toString(QLatin1String("yyyy-MM-dd")));
    m_ui->lblTime->setText(now.toString(QLatin1String("HH:mm:ss")));

    ++m_elapsedSeconds;
    const int h = m_elapsedSeconds / 3600;
    const int m = (m_elapsedSeconds % 3600) / 60;
    const int s = m_elapsedSeconds % 60;

    m_ui->lblElapsedTime->setText(
        QString("Elapsed: %1:%2:%3")
            .arg(h, 2, 10, QChar('0'))
            .arg(m, 2, 10, QChar('0'))
            .arg(s, 2, 10, QChar('0')));
}
