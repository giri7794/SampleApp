/**
 * @file dp_app_homewindow.cpp
 * @brief Home window implementation.
 */

#include "dp_app_homewindow.h"
#include "ui_dp_app_homewindow.h"
#include "dp_app_aboutpage.h"
#include "dp_app_adminpage.h"
#include "dp_app_configpage.h"
#include "dp_app_maintenancepage.h"
#include "dp_app_homepage.h"

#include "module/communication/dp_wrp_productpro.h"
#include "module/logging/dp_wrp_loggingpro.h"

#include <QTimer>
#include <QListWidgetItem>
#include <QApplication>
#include <QStyle>
#include <QCloseEvent>
#include <QSettings>
#include <QCoreApplication>
#include <string>

/* ------------------------------------------------------------------ */
/* Navigation table                                                    */
/* ------------------------------------------------------------------ */

namespace {

struct NavEntry {
    const char             *label;
    QStyle::StandardPixmap  icon;
    int                     pageIndex; /* stkPages index */
    int                     minRole;   /* 0=all, 1=admin+, 2=developer only */
};

/* Order matches approved spec: Administrator, Home, Configuration, Maintenance, About */
static const NavEntry NAV_ENTRIES[] = {
    { "Administrator", QStyle::SP_ComputerIcon,           0, 2 },
    { "Home",          QStyle::SP_DesktopIcon,            1, 0 },
    { "Configuration", QStyle::SP_FileDialogDetailedView, 2, 1 },
    { "Maintenance",   QStyle::SP_MessageBoxWarning,      3, 1 },
    { "About",         QStyle::SP_MessageBoxInformation,  4, 0 },
};

static constexpr int TOTAL_NAV_ENTRIES = 5;
static constexpr int PAGE_ABOUT_INDEX  = 4; /* AboutPage is added as stkPages index 4 */

static int roleFromUsername(const QString &username)
{
    if (username.compare(QLatin1String("developer"), Qt::CaseInsensitive) == 0) { return 2; }
    if (username.compare(QLatin1String("admin"),     Qt::CaseInsensitive) == 0) { return 1; }
    return 0;
}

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
    , m_comm(std::make_unique<ProductWrapper>())
{
    m_ui->setupUi(this);

    /* Read board_id and default port settings from settings.ini, then configure. */
    {
        const QString settingsFile =
            QCoreApplication::applicationDirPath() + QLatin1String("/settings.ini");
        QSettings ini(settingsFile, QSettings::IniFormat);

        /* Board ID: stored as hex string, e.g. "0x1D6B" or decimal "7547". */
        const QString boardIdStr =
            ini.value(QLatin1String("General/board_id"), QLatin1String("0x0000")).toString();
        bool ok = false;
        const U16BIT boardId =
            static_cast<U16BIT>(boardIdStr.toUInt(&ok, 0));
        m_comm->setBoardId(ok ? boardId : 0U);

        /* Default port settings — configure framing before any open call. */
        static const U32BIT BAUD_MAP[] = {9600U,19200U,38400U,57600U,115200U,230400U};
        auto baudFromIni = [&](const QString &key) -> U32BIT {
            const U32BIT v = ini.value(key, QLatin1String("115200")).toString().toUInt();
            for (U32BIT b : BAUD_MAP) { if (b == v) { return v; } }
            return 115200U;
        };
        auto parityFromIni = [&](const QString &key) -> SerialPort::Parity {
            const QString p = ini.value(key, QLatin1String("none")).toString().toLower();
            if (p == QLatin1String("even")) { return SerialPort::Parity::Even; }
            if (p == QLatin1String("odd"))  { return SerialPort::Parity::Odd;  }
            return SerialPort::Parity::None;
        };
        auto stopFromIni = [&](const QString &key) -> SerialPort::StopBits {
            return (ini.value(key, 1).toInt() == 2)
                   ? SerialPort::StopBits::Two : SerialPort::StopBits::One;
        };

        SerialPort::Config cfgCfg;
        cfgCfg.baudRate    = baudFromIni(QLatin1String("CommPort/config_port_baud"));
        cfgCfg.dataBits    = static_cast<U8BIT>(
                                 ini.value(QLatin1String("CommPort/config_port_databits"), 8).toInt());
        cfgCfg.parity      = parityFromIni(QLatin1String("CommPort/config_port_parity"));
        cfgCfg.stopBits    = stopFromIni(QLatin1String("CommPort/config_port_stopbits"));
        cfgCfg.flowControl = SerialPort::FlowControl::None;
        m_comm->configurePort(false, cfgCfg);

        SerialPort::Config healthCfg;
        healthCfg.baudRate    = baudFromIni(QLatin1String("CommPort/health_port_baud"));
        healthCfg.dataBits    = static_cast<U8BIT>(
                                    ini.value(QLatin1String("CommPort/health_port_databits"), 8).toInt());
        healthCfg.parity      = parityFromIni(QLatin1String("CommPort/health_port_parity"));
        healthCfg.stopBits    = stopFromIni(QLatin1String("CommPort/health_port_stopbits"));
        healthCfg.flowControl = SerialPort::FlowControl::None;
        m_comm->configurePort(true, healthCfg);

        /* Attempt to open ports (no-op in simulation; graceful failure in hardware mode). */
        const std::string cfgPortName =
            ini.value(QLatin1String("CommPort/config_port_name"), QLatin1String("COM1"))
               .toString().toStdString();
        const std::string healthPortName =
            ini.value(QLatin1String("CommPort/health_port_name"), QLatin1String("COM2"))
               .toString().toStdString();
        m_comm->openConfigPort(cfgPortName);
        m_comm->openHealthPort(healthPortName);
    }

    /* Replace placeholder at stkPages[0] with the live AdminPage. */
    {
        AdminPage *adminPage = new AdminPage(m_username, this);
        QWidget * const placeholder = m_ui->stkPages->widget(0);
        m_ui->stkPages->removeWidget(placeholder);
        placeholder->deleteLater();
        m_ui->stkPages->insertWidget(0, adminPage);
    }

    /* Replace placeholder at stkPages[1] with the live HomePage. */
    {
        HomePage *homePage =
            new HomePage(m_username, m_comm.get(), this);
        QWidget * const placeholder = m_ui->stkPages->widget(1);
        m_ui->stkPages->removeWidget(placeholder);
        placeholder->deleteLater();
        m_ui->stkPages->insertWidget(1, homePage);
    }

    /* Replace placeholder at stkPages[2] with the live ConfigurationPage. */
    {
        ConfigurationPage *cfgPage =
            new ConfigurationPage(m_username, m_comm.get(), this);
        QWidget * const placeholder = m_ui->stkPages->widget(2);
        m_ui->stkPages->removeWidget(placeholder);
        placeholder->deleteLater();
        m_ui->stkPages->insertWidget(2, cfgPage);
    }

    /* Replace placeholder at stkPages[3] with the live MaintenancePage. */
    {
        MaintenancePage *maintPage =
            new MaintenancePage(m_username, m_comm.get(), this);
        QWidget * const placeholder = m_ui->stkPages->widget(3);
        m_ui->stkPages->removeWidget(placeholder);
        placeholder->deleteLater();
        m_ui->stkPages->insertWidget(3, maintPage);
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
    const int userRole = roleFromUsername(m_username);

    m_navCount = 0;

    for (int i = 0; i < TOTAL_NAV_ENTRIES; ++i) {
        if (NAV_ENTRIES[i].minRole > userRole) {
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
