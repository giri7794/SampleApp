/**
 * @file dp_app_homewindow.cpp
 * @brief Home window implementation.
 */

#include "dp_app_homewindow.h"
#include "ui_dp_app_homewindow.h"
#include "dp_app_aboutpage.h"
#include "dp_app_adminpage.h"

#include "module/logging/dp_wrp_loggingpro.h"

#include <QTimer>
#include <QListWidgetItem>
#include <QApplication>
#include <QStyle>
#include <QCloseEvent>
#include <string>

/* ------------------------------------------------------------------ */
/* Navigation table                                                    */
/* ------------------------------------------------------------------ */

namespace {

struct NavEntry {
    const char             *label;
    QStyle::StandardPixmap  icon;
    int                     pageIndex; /* stkPages index */
    bool                    adminOnly;
};

/* Order matches approved spec: Administrator, Home, Configuration, Maintenance, About */
static const NavEntry NAV_ENTRIES[] = {
    { "Administrator", QStyle::SP_ComputerIcon,           0, true  },
    { "Home",          QStyle::SP_DesktopIcon,            1, false },
    { "Configuration", QStyle::SP_FileDialogDetailedView, 2, false },
    { "Maintenance",   QStyle::SP_MessageBoxWarning,      3, false },
    { "About",         QStyle::SP_MessageBoxInformation,  4, false },
};

static constexpr int TOTAL_NAV_ENTRIES = 5;
static constexpr int PAGE_ABOUT_INDEX  = 4; /* AboutPage is added as stkPages index 4 */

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
    , m_elapsedSeconds(-1) /* first onTimerTick() brings this to 0 */
    , m_sidebarExpanded(true)
    , m_navPageMap()        /* zero-initialised */
    , m_navEntryMap()       /* zero-initialised */
    , m_navCount(0)
{
    m_ui->setupUi(this);

    /* Replace placeholder at stkPages[0] with the live AdminPage. */
    {
        AdminPage *adminPage = new AdminPage(m_username, this);
        QWidget * const placeholder = m_ui->stkPages->widget(0);
        m_ui->stkPages->removeWidget(placeholder);
        placeholder->deleteLater();
        m_ui->stkPages->insertWidget(0, adminPage);
    }

    /* Add the About page as stkPages index 4 (beyond the 4 .ui placeholders). */
    m_aboutPage = new AboutPage(this);
    m_ui->stkPages->addWidget(m_aboutPage);

    setupNavigation();

    /* Footer: show authenticated user in uppercase. */
    m_ui->lblLoginUser->setText(m_username.toUpper());

    /* 1-second timer for footer date / time / elapsed. */
    connect(m_timer, &QTimer::timeout, this, &HomeWindow::onTimerTick);
    m_timer->start(1000);
    onTimerTick(); /* populate footer immediately without waiting 1 s */

    /* Menu toggle. */
    connect(m_ui->btnMenu, &QPushButton::clicked,
            this, &HomeWindow::onMenuClicked);

    /* Set default page (About = last entry) before connecting nav signal. */
    const int defaultRow = m_navCount - 1;
    m_ui->stkPages->setCurrentIndex(PAGE_ABOUT_INDEX);
    m_ui->lstNavigation->setCurrentRow(defaultRow);

    /* Wire navigation last so the setCurrentRow above does not fire onPageChanged. */
    connect(m_ui->lstNavigation, &QListWidget::currentRowChanged,
            this, &HomeWindow::onPageChanged);
}

HomeWindow::~HomeWindow()
{
    delete m_ui;
}

void HomeWindow::closeEvent(QCloseEvent *event)
{
    const std::string un = m_username.toStdString();
    LogAction(un.c_str(), "Application", "Logout", "SUCCESS");
    event->accept();
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void HomeWindow::setupNavigation()
{
    QStyle *style = QApplication::style();
    const bool isAdmin =
        (m_username.compare(QLatin1String("admin"), Qt::CaseInsensitive) == 0);

    m_navCount = 0;

    for (int i = 0; i < TOTAL_NAV_ENTRIES; ++i) {
        if (NAV_ENTRIES[i].adminOnly && !isAdmin) {
            continue;
        }

        m_navPageMap[m_navCount]  = NAV_ENTRIES[i].pageIndex;
        m_navEntryMap[m_navCount] = i;

        QListWidgetItem *item = new QListWidgetItem(
            style->standardIcon(NAV_ENTRIES[i].icon),
            QLatin1String(NAV_ENTRIES[i].label));
        m_ui->lstNavigation->addItem(item);

        ++m_navCount;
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

    for (int i = 0; i < m_navCount; ++i) {
        m_ui->lstNavigation->item(i)->setText(
            m_sidebarExpanded
            ? QLatin1String(NAV_ENTRIES[m_navEntryMap[i]].label)
            : QString());
    }
}

void HomeWindow::onPageChanged(int row)
{
    if (row < 0 || row >= m_navCount) {
        return;
    }
    m_ui->stkPages->setCurrentIndex(m_navPageMap[row]);
    const std::string un = m_username.toStdString();
    LogAction(un.c_str(), "Navigation",
              NAV_ENTRIES[m_navEntryMap[row]].label, "SUCCESS");
}

void HomeWindow::onTimerTick()
{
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
