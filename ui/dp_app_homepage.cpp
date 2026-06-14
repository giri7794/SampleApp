/**
 * @file dp_app_homepage.cpp
 * @brief Home screen implementation — 5 dock widgets + acquisition thread.
 */

#include "dp_app_homepage.h"
#include "dp_app_acquisitionthread.h"
#include "dp_app_authdialog.h"
#include "dp_app_interlockdialog.h"
#include "module/communication/dp_wrp_productpro.h"
#include "module/configdb/dp_app_configdb.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QToolBar>
#include <QDockWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QSpinBox>
#include <QLabel>
#include <QWidget>
#include <QVBoxLayout>
#include <QShowEvent>
#include <QPainter>
#include <QPixmap>
#include <QElapsedTimer>

#include <cstdlib>
#include <cmath>

/* ------------------------------------------------------------------ */
/* Column indices and fixed widths                                     */
/* ------------------------------------------------------------------ */

namespace {

/* Parameter Display columns */
static constexpr int PD_COL_PARAM   = 0;
static constexpr int PD_COL_UNIT    = 1;
static constexpr int PD_COL_VALUE   = 2;
static constexpr int PD_COL_STATUS  = 3;

static constexpr int PD_W_PARAM     = 180;
static constexpr int PD_W_UNIT      = 80;
static constexpr int PD_W_VALUE     = 120;
static constexpr int PD_W_STATUS    = 100;

/* System Configuration columns */
static constexpr int SC_COL_PARAM   = 0;
static constexpr int SC_COL_UNIT    = 1;
static constexpr int SC_COL_SETVAL  = 2;
static constexpr int SC_COL_CONFIG  = 3;
static constexpr int SC_COL_FETCH   = 4;

/* Analog Outputs columns */
static constexpr int AO_COL_PARAM   = 0;
static constexpr int AO_COL_VALUE   = 1;
static constexpr int AO_COL_ENABLE  = 2;
static constexpr int AO_COL_DISABLE = 3;
static constexpr int AO_COL_FETCH   = 4;

/* Discrete Outputs columns */
static constexpr int DO_COL_PARAM   = 0;
static constexpr int DO_COL_ON      = 1;
static constexpr int DO_COL_OFF     = 2;
static constexpr int DO_COL_STATUS  = 3;

/* Discrete Inputs columns */
static constexpr int DI_COL_PARAM   = 0;
static constexpr int DI_COL_STATUS  = 1;

/* LED pixmap size */
static constexpr int LED_SIZE       = 14;

/* ---- LED pixmap cache ---- */
/* Declared as pointers to avoid static-init-before-QApplication crash (Qt 6). */
static QPixmap *s_ledGreen = nullptr;
static QPixmap *s_ledRed   = nullptr;
static QPixmap *s_ledGrey  = nullptr;

static QPixmap makeLedPixmap(const QColor &color)
{
    QPixmap pm(LED_SIZE, LED_SIZE);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QBrush(color));
    p.setPen(QPen(color.darker(160), 1));
    p.drawEllipse(1, 1, LED_SIZE - 2, LED_SIZE - 2);
    return pm;
}

static void initLeds()
{
    if (s_ledGreen == nullptr) {
        s_ledGreen = new QPixmap(makeLedPixmap(QColor(0x22, 0xAA, 0x22)));
        s_ledRed   = new QPixmap(makeLedPixmap(QColor(0xCC, 0x22, 0x22)));
        s_ledGrey  = new QPixmap(makeLedPixmap(QColor(0x88, 0x88, 0x88)));
    }
}

/* ---- EU expression evaluator ---- */
/*
 * Evaluates a simple arithmetic expression string with a single variable 'x'.
 * Grammar:
 *   expr   = term   (('+' | '-') term)*
 *   term   = factor (('*' | '/') factor)*
 *   factor = '-' factor | '(' expr ')' | NUMBER | 'x' | 'X'
 * Returns x unchanged on parse error.
 */
struct EuParser {
    const char *pos;
    double      xVal;
    bool        ok;

    explicit EuParser(const char *str, double x)
        : pos(str), xVal(x), ok(true) {}

    void skipWs() {
        while (*pos == ' ' || *pos == '\t') { ++pos; }
    }

    double parseExpr() {
        double val = parseTerm();
        skipWs();
        while (*pos == '+' || *pos == '-') {
            const char op = *pos++;
            const double rhs = parseTerm();
            val = (op == '+') ? (val + rhs) : (val - rhs);
            skipWs();
        }
        return val;
    }

    double parseTerm() {
        double val = parseFactor();
        skipWs();
        while (*pos == '*' || *pos == '/') {
            const char op = *pos++;
            const double rhs = parseFactor();
            if (op == '/') {
                if (rhs == 0.0) { ok = false; return 0.0; }
                val /= rhs;
            } else {
                val *= rhs;
            }
            skipWs();
        }
        return val;
    }

    double parseFactor() {
        skipWs();
        if (*pos == '-') {
            ++pos;
            return -parseFactor();
        }
        if (*pos == '(') {
            ++pos;
            const double val = parseExpr();
            skipWs();
            if (*pos == ')') { ++pos; } else { ok = false; }
            return val;
        }
        if (*pos == 'x' || *pos == 'X') {
            ++pos;
            return xVal;
        }
        if (*pos == '.' || (*pos >= '0' && *pos <= '9')) {
            char *end = nullptr;
            const double val = std::strtod(pos, &end);
            if (end == pos) { ok = false; return 0.0; }
            pos = end;
            return val;
        }
        ok = false;
        return 0.0;
    }
};

/**
 * @brief Converts voltage @p x to an engineering unit value using @p expr.
 *
 * @p expr is a simple arithmetic expression with 'x' as the voltage variable.
 * Examples: "x * 40", "x / 0.025 + 10", "(x - 0.5) * 100".
 * Returns @p x unchanged if @p expr is empty, is just "x", or fails to parse.
 */
static double evalEuExpression(const QString &expr, double x)
{
    if (expr.isEmpty()) { return x; }
    const QByteArray utf8 = expr.toUtf8();
    EuParser parser(utf8.constData(), x);
    const double result = parser.parseExpr();
    return parser.ok ? result : x;
}

/** @brief Converts a raw 12-bit ADC count to engineering units via voltage. */
static double adcToEu(U16BIT raw, const QString &euExpression)
{
    static constexpr double ADC_REF   = 2.5;
    static constexpr double ADC_SCALE = 4095.0; /* 0x0FFF */
    const double voltage = static_cast<double>(raw & 0x0FFFU) * ADC_REF / ADC_SCALE;
    return evalEuExpression(euExpression, voltage);
}

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

HomePage::HomePage(const QString &username, ProductWrapper *wrapper,
                   QWidget *parent)
    : QMainWindow(parent)
    , m_username(username)
    , m_wrapper(wrapper)
    , m_acqThread(new AcquisitionThread(wrapper, this))
    , m_populated(false)
    , m_btnReset(nullptr)
    , m_btnRead(nullptr)
    , m_btnStartAcq(nullptr)
    , m_btnStopAcq(nullptr)
    , m_ledConfigPort(nullptr)
    , m_ledAcqStatus(nullptr)
    , m_dockDiscreteIn(nullptr)
    , m_dockAnalogOut(nullptr)
    , m_dockParamDisplay(nullptr)
    , m_dockSysConfig(nullptr)
    , m_dockDiscreteOut(nullptr)
    , m_tblDiscreteIn(nullptr)
    , m_tblSysConfig(nullptr)
    , m_tblParamDisplay(nullptr)
    , m_tblDiscreteOut(nullptr)
    , m_tblAnalogOut(nullptr)
    , m_lblReadStatus(nullptr)
    , m_lblReadTime(nullptr)
    , m_prevIntlkStatus(0U)
{
    initLeds();
    setWindowFlags(windowFlags() & ~Qt::Window);

    /* ---- Bottom toolbar ---- */
    QToolBar *toolBar = new QToolBar(QLatin1String("Control"), this);
    toolBar->setMovable(false);
    toolBar->setFloatable(false);

    m_btnReset    = new QPushButton(QLatin1String("Reset"),             this);
    m_btnRead     = new QPushButton(QLatin1String("Read"),              this);
    m_btnStartAcq = new QPushButton(QLatin1String("Start Acquisition"), this);
    m_btnStopAcq  = new QPushButton(QLatin1String("Stop Acquisition"),  this);
    QPushButton *btnResetLayout = new QPushButton(QLatin1String("Reset Layout"), this);
    m_btnStopAcq->setEnabled(false);

    toolBar->addWidget(m_btnReset);
    toolBar->addSeparator();
    toolBar->addWidget(m_btnRead);
    toolBar->addSeparator();
    toolBar->addWidget(m_btnStartAcq);
    toolBar->addWidget(m_btnStopAcq);
    toolBar->addSeparator();
    toolBar->addWidget(btnResetLayout);

    /* Status LED indicators — right side of toolbar */
    toolBar->addSeparator();

    m_ledConfigPort = new QLabel(this);
    m_ledConfigPort->setPixmap(*s_ledGrey);
    m_ledConfigPort->setToolTip(QLatin1String("Config Port"));
    toolBar->addWidget(new QLabel(QLatin1String(" Config:"), this));
    toolBar->addWidget(m_ledConfigPort);

    toolBar->addSeparator();

    m_ledAcqStatus = new QLabel(this);
    m_ledAcqStatus->setPixmap(*s_ledGrey);
    m_ledAcqStatus->setToolTip(QLatin1String("Acquisition"));
    toolBar->addWidget(new QLabel(QLatin1String(" Acq:"), this));
    toolBar->addWidget(m_ledAcqStatus);

    toolBar->addSeparator();

    m_lblReadStatus = new QLabel(this);
    m_lblReadStatus->setStyleSheet(QLatin1String("color: #cc6600; font-weight: bold;"));
    m_lblReadStatus->setVisible(false);
    toolBar->addWidget(m_lblReadStatus);

    m_lblReadTime = new QLabel(this);
    m_lblReadTime->setStyleSheet(QLatin1String("color: #0055cc; font-weight: bold;"));
    m_lblReadTime->setVisible(false);
    toolBar->addWidget(m_lblReadTime);

    addToolBar(Qt::BottomToolBarArea, toolBar);

    connect(m_btnReset,     &QPushButton::clicked, this, &HomePage::onBtnResetClicked);
    connect(m_btnRead,      &QPushButton::clicked, this, &HomePage::onBtnReadClicked);
    connect(m_btnStartAcq,  &QPushButton::clicked, this, &HomePage::onBtnStartAcqClicked);
    connect(m_btnStopAcq,   &QPushButton::clicked, this, &HomePage::onBtnStopAcqClicked);
    connect(btnResetLayout, &QPushButton::clicked, this, &HomePage::onResetLayoutClicked);

    /* ---- Minimal central widget (required by QMainWindow) ---- */
    QWidget *central = new QWidget(this);
    central->setMinimumSize(0, 0);
    setCentralWidget(central);

    /* ---- Build dock widgets ---- */
    m_dockDiscreteIn   = buildDockDiscreteIn();
    m_dockAnalogOut    = buildDockAnalogOut();
    m_dockSysConfig    = buildDockSysConfig();
    m_dockParamDisplay = buildDockParamDisplay();
    m_dockDiscreteOut  = buildDockDiscreteOut();

    /* ---- Apply default dock layout ---- */
    applyDefaultDockLayout();

    /* ---- Acquisition thread signals ---- */
    connect(m_acqThread, &AcquisitionThread::sigHealthDataReceived,
            this, &HomePage::onHealthDataReceived);
    connect(m_acqThread, &AcquisitionThread::sigAcquisitionError,
            this, &HomePage::onAcquisitionError);

    populateDocks();
}

HomePage::~HomePage()
{
    if (m_acqThread->isRunning()) {
        m_acqThread->requestStop();
        m_acqThread->wait(3000);
    }
}

/* ------------------------------------------------------------------ */
/* showEvent                                                           */
/* ------------------------------------------------------------------ */

void HomePage::showEvent(QShowEvent *event)
{
    QMainWindow::showEvent(event);
    if (!m_populated && ConfigDatabase::isOpen()) {
        populateDocks();
    }
    if (m_defaultDockState.isEmpty()) {
        m_defaultDockState = saveState();
    }
}

/* ------------------------------------------------------------------ */
/* Layout helpers                                                      */
/* ------------------------------------------------------------------ */

void HomePage::applyDefaultDockLayout()
{
    setCorner(Qt::BottomLeftCorner,  Qt::BottomDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::BottomDockWidgetArea);

    /* DI top-left; PD to its right; AO below DI. */
    addDockWidget(Qt::LeftDockWidgetArea, m_dockDiscreteIn);
    splitDockWidget(m_dockDiscreteIn, m_dockParamDisplay, Qt::Horizontal);
    splitDockWidget(m_dockDiscreteIn, m_dockAnalogOut,    Qt::Vertical);

    addDockWidget(Qt::BottomDockWidgetArea, m_dockSysConfig);
    addDockWidget(Qt::BottomDockWidgetArea, m_dockDiscreteOut);
    splitDockWidget(m_dockSysConfig, m_dockDiscreteOut, Qt::Horizontal);
}

/* ------------------------------------------------------------------ */
/* Dock builders                                                       */
/* ------------------------------------------------------------------ */

QDockWidget *HomePage::buildDockDiscreteIn()
{
    m_tblDiscreteIn = new QTableWidget(0, 2, this);
    m_tblDiscreteIn->setHorizontalHeaderLabels(
        {QLatin1String("Parameter Name"), QLatin1String("Status")});

    QHeaderView *hdr = m_tblDiscreteIn->horizontalHeader();
    hdr->setSectionResizeMode(QHeaderView::Fixed);
    hdr->setStretchLastSection(false);
    m_tblDiscreteIn->setColumnWidth(DI_COL_PARAM,  PD_W_PARAM);
    m_tblDiscreteIn->setColumnWidth(DI_COL_STATUS, PD_W_STATUS);
    m_tblDiscreteIn->verticalHeader()->setVisible(false);
    m_tblDiscreteIn->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tblDiscreteIn->setSelectionMode(QAbstractItemView::NoSelection);

    QDockWidget *dock = new QDockWidget(QLatin1String("Discrete Inputs"), this);
    dock->setWidget(m_tblDiscreteIn);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    return dock;
}

QDockWidget *HomePage::buildDockSysConfig()
{
    m_tblSysConfig = new QTableWidget(0, 5, this);
    m_tblSysConfig->setHorizontalHeaderLabels(
        {QLatin1String("Parameter Name"), QLatin1String("Unit"),
         QLatin1String("Set Value"),      QLatin1String("Config"),
         QLatin1String("Fetch")});

    QHeaderView *hdr = m_tblSysConfig->horizontalHeader();
    hdr->setSectionResizeMode(QHeaderView::Fixed);
    hdr->setStretchLastSection(false);
    m_tblSysConfig->setColumnWidth(SC_COL_PARAM,  PD_W_PARAM);
    m_tblSysConfig->setColumnWidth(SC_COL_UNIT,   PD_W_UNIT);
    m_tblSysConfig->setColumnWidth(SC_COL_SETVAL, PD_W_VALUE);
    m_tblSysConfig->setColumnWidth(SC_COL_CONFIG, PD_W_STATUS);
    m_tblSysConfig->setColumnWidth(SC_COL_FETCH,  PD_W_STATUS);
    m_tblSysConfig->verticalHeader()->setVisible(false);
    m_tblSysConfig->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tblSysConfig->setSelectionMode(QAbstractItemView::NoSelection);

    QDockWidget *dock = new QDockWidget(QLatin1String("System Configuration"), this);
    dock->setWidget(m_tblSysConfig);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    return dock;
}

QDockWidget *HomePage::buildDockParamDisplay()
{
    m_tblParamDisplay = new QTableWidget(0, 4, this);
    m_tblParamDisplay->setHorizontalHeaderLabels(
        {QLatin1String("Parameter Name"), QLatin1String("Unit"),
         QLatin1String("Value"),          QLatin1String("Status")});

    QHeaderView *hdr = m_tblParamDisplay->horizontalHeader();
    hdr->setSectionResizeMode(QHeaderView::Fixed);
    hdr->setStretchLastSection(false);
    m_tblParamDisplay->setColumnWidth(PD_COL_PARAM,  PD_W_PARAM);
    m_tblParamDisplay->setColumnWidth(PD_COL_UNIT,   PD_W_UNIT);
    m_tblParamDisplay->setColumnWidth(PD_COL_VALUE,  PD_W_VALUE);
    m_tblParamDisplay->setColumnWidth(PD_COL_STATUS, PD_W_STATUS);
    m_tblParamDisplay->verticalHeader()->setVisible(false);
    m_tblParamDisplay->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tblParamDisplay->setSelectionMode(QAbstractItemView::NoSelection);

    QDockWidget *dock = new QDockWidget(QLatin1String("Parameter Display"), this);
    dock->setWidget(m_tblParamDisplay);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    return dock;
}

QDockWidget *HomePage::buildDockDiscreteOut()
{
    m_tblDiscreteOut = new QTableWidget(0, 4, this);
    m_tblDiscreteOut->setHorizontalHeaderLabels(
        {QLatin1String("Parameter Name"), QLatin1String("ON"),
         QLatin1String("OFF"),            QLatin1String("Status")});

    QHeaderView *hdr = m_tblDiscreteOut->horizontalHeader();
    hdr->setSectionResizeMode(QHeaderView::Fixed);
    hdr->setStretchLastSection(false);
    m_tblDiscreteOut->setColumnWidth(DO_COL_PARAM,  PD_W_PARAM);
    m_tblDiscreteOut->setColumnWidth(DO_COL_ON,     PD_W_STATUS);
    m_tblDiscreteOut->setColumnWidth(DO_COL_OFF,    PD_W_STATUS);
    m_tblDiscreteOut->setColumnWidth(DO_COL_STATUS, PD_W_STATUS);
    m_tblDiscreteOut->verticalHeader()->setVisible(false);
    m_tblDiscreteOut->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tblDiscreteOut->setSelectionMode(QAbstractItemView::NoSelection);

    QDockWidget *dock = new QDockWidget(QLatin1String("Discrete Outputs"), this);
    dock->setWidget(m_tblDiscreteOut);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    return dock;
}

QDockWidget *HomePage::buildDockAnalogOut()
{
    m_tblAnalogOut = new QTableWidget(0, 5, this);
    m_tblAnalogOut->setHorizontalHeaderLabels(
        {QLatin1String("Parameter Name"), QLatin1String("Value"),
         QLatin1String("Enable"),         QLatin1String("Disable"),
         QLatin1String("Fetch")});

    QHeaderView *hdr = m_tblAnalogOut->horizontalHeader();
    hdr->setSectionResizeMode(QHeaderView::Fixed);
    hdr->setStretchLastSection(false);
    m_tblAnalogOut->setColumnWidth(AO_COL_PARAM,   PD_W_PARAM);
    m_tblAnalogOut->setColumnWidth(AO_COL_VALUE,   PD_W_VALUE);
    m_tblAnalogOut->setColumnWidth(AO_COL_ENABLE,  PD_W_STATUS);
    m_tblAnalogOut->setColumnWidth(AO_COL_DISABLE, PD_W_STATUS);
    m_tblAnalogOut->setColumnWidth(AO_COL_FETCH,   PD_W_STATUS);
    m_tblAnalogOut->verticalHeader()->setVisible(false);
    m_tblAnalogOut->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tblAnalogOut->setSelectionMode(QAbstractItemView::NoSelection);

    QDockWidget *dock = new QDockWidget(QLatin1String("Analog Outputs"), this);
    dock->setWidget(m_tblAnalogOut);
    dock->setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
    return dock;
}

/* ------------------------------------------------------------------ */
/* populateDocks                                                       */
/* ------------------------------------------------------------------ */

void HomePage::populateDocks()
{
    m_adcParams.clear();
    m_dacParams.clear();
    m_doutParams.clear();
    m_dinParams.clear();
    m_interlockButtons.clear();
    m_cachedErrValues.clear();
    m_prevIntlkStatus = 0U;
    m_tblParamDisplay->setRowCount(0);
    m_tblSysConfig->setRowCount(0);
    m_tblAnalogOut->setRowCount(0);
    m_tblDiscreteOut->setRowCount(0);
    m_tblDiscreteIn->setRowCount(0);

    if (!ConfigDatabase::isOpen()) { return; }

    QSqlQuery q(QSqlDatabase::database(
        QLatin1String(ConfigDatabase::CONNECTION_NAME)));

    /* ---- ADC → Parameter Display ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, unit, eu_expression,"
        "       obs_value_reg_addr, err_value_reg_addr,"
        "       interlock_reg_addr, interlock_status_bit,"
        "       bypass_reg_addr, bypass_bit,"
        "       interlock_reset_reg_addr, reset_bit,"
        "       minimum, maximum"
        " FROM config_adc ORDER BY sequence_no"));

    int r = 0;
    while (q.next()) {
        AdcParam p;
        p.name         = q.value(0).toString();
        p.unit         = q.value(1).toString();
        p.euExpression = q.value(2).toString();
        p.obsAddr      = static_cast<U16BIT>(q.value(3).toString().toUInt(nullptr, 16));
        p.errAddr      = static_cast<U16BIT>(q.value(4).toString().toUInt(nullptr, 16));
        p.intlkAddr    = static_cast<U16BIT>(q.value(5).toString().toUInt(nullptr, 16));
        p.intlkBit     = static_cast<U8BIT> (q.value(6).toInt());
        p.bypassAddr   = static_cast<U16BIT>(q.value(7).toString().toUInt(nullptr, 16));
        p.bypassBit    = static_cast<U8BIT> (q.value(8).toInt());
        p.resetAddr    = static_cast<U16BIT>(q.value(9).toString().toUInt(nullptr, 16));
        p.resetBit     = static_cast<U8BIT> (q.value(10).toInt());
        p.minimum      = q.value(11).toDouble();
        p.maximum      = q.value(12).toDouble();
        m_adcParams.append(p);
        m_cachedErrValues.append(0U);

        m_tblParamDisplay->insertRow(r);

        QTableWidgetItem *itmName = new QTableWidgetItem(p.name);
        itmName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_tblParamDisplay->setItem(r, PD_COL_PARAM, itmName);

        QTableWidgetItem *itmUnit = new QTableWidgetItem(p.unit);
        itmUnit->setTextAlignment(Qt::AlignCenter);
        m_tblParamDisplay->setItem(r, PD_COL_UNIT, itmUnit);

        QTableWidgetItem *itmVal = new QTableWidgetItem(QLatin1String("—"));
        itmVal->setTextAlignment(Qt::AlignCenter);
        m_tblParamDisplay->setItem(r, PD_COL_VALUE, itmVal);

        /* Interlock / Status button — default: Green "Interlock". */
        QPushButton *btnIntlk = new QPushButton(QLatin1String("Interlock"), this);
        btnIntlk->setStyleSheet(
            QLatin1String("background-color: #22a222; color: white; font-weight: bold;"));
        const int capturedRow = r;
        connect(btnIntlk, &QPushButton::clicked, this, [this, capturedRow]() {
            openInterlockDialog(capturedRow);
        });
        m_tblParamDisplay->setCellWidget(r, PD_COL_STATUS, btnIntlk);
        m_interlockButtons.append(btnIntlk);

        ++r;
    }

    /* ---- DAC → System Configuration + Analog Outputs ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, unit,"
        "       set_value_reg_addr,"
        "       dac_enable_reg_addr, dac_enable_bit,"
        "       minimum, maximum"
        " FROM config_dac ORDER BY sequence_no"));

    r = 0;
    while (q.next()) {
        DacParam p;
        p.name    = q.value(0).toString();
        p.unit    = q.value(1).toString();
        p.setAddr = static_cast<U16BIT>(q.value(2).toString().toUInt(nullptr, 16));
        p.enAddr  = static_cast<U16BIT>(q.value(3).toString().toUInt(nullptr, 16));
        p.enBit   = static_cast<U8BIT> (q.value(4).toInt());
        p.minimum = q.value(5).toDouble();
        p.maximum = q.value(6).toDouble();
        m_dacParams.append(p);

        /* System Configuration row */
        m_tblSysConfig->insertRow(r);

        QTableWidgetItem *itmName = new QTableWidgetItem(p.name);
        itmName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_tblSysConfig->setItem(r, SC_COL_PARAM, itmName);

        QTableWidgetItem *itmUnit = new QTableWidgetItem(p.unit);
        itmUnit->setTextAlignment(Qt::AlignCenter);
        m_tblSysConfig->setItem(r, SC_COL_UNIT, itmUnit);

        QSpinBox *spb = new QSpinBox;
        spb->setRange(0, 65535);
        m_tblSysConfig->setCellWidget(r, SC_COL_SETVAL, spb);

        const int cr = r;
        QPushButton *btnCfg = new QPushButton(QLatin1String("Config"));
        connect(btnCfg, &QPushButton::clicked, this, [this, cr]() {
            if (requireAuth(QLatin1String("Write ") + m_dacParams.at(cr).name)) {
                execSysConfigWrite(cr);
            }
        });
        m_tblSysConfig->setCellWidget(r, SC_COL_CONFIG, btnCfg);

        QPushButton *btnFetch = new QPushButton(QLatin1String("Fetch"));
        connect(btnFetch, &QPushButton::clicked, this, [this, cr]() {
            execSysConfigFetch(cr);
        });
        m_tblSysConfig->setCellWidget(r, SC_COL_FETCH, btnFetch);

        /* Analog Outputs row */
        m_tblAnalogOut->insertRow(r);

        QTableWidgetItem *itmAName = new QTableWidgetItem(p.name);
        itmAName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_tblAnalogOut->setItem(r, AO_COL_PARAM, itmAName);

        QLabel *lblVal = new QLabel(QLatin1String("—"));
        lblVal->setAlignment(Qt::AlignCenter);
        m_tblAnalogOut->setCellWidget(r, AO_COL_VALUE, lblVal);

        QPushButton *btnEn = new QPushButton(QLatin1String("Enable"));
        connect(btnEn, &QPushButton::clicked, this, [this, cr]() {
            if (requireAuth(QLatin1String("Enable DAC ") + m_dacParams.at(cr).name)) {
                execDacEnable(cr);
            }
        });
        m_tblAnalogOut->setCellWidget(r, AO_COL_ENABLE, btnEn);

        QPushButton *btnDis = new QPushButton(QLatin1String("Disable"));
        connect(btnDis, &QPushButton::clicked, this, [this, cr]() {
            if (requireAuth(QLatin1String("Disable DAC ") + m_dacParams.at(cr).name)) {
                execDacDisable(cr);
            }
        });
        m_tblAnalogOut->setCellWidget(r, AO_COL_DISABLE, btnDis);

        QPushButton *btnDacFetch = new QPushButton(QLatin1String("Fetch"));
        connect(btnDacFetch, &QPushButton::clicked, this, [this, cr]() {
            execDacFetch(cr);
        });
        m_tblAnalogOut->setCellWidget(r, AO_COL_FETCH, btnDacFetch);

        ++r;
    }

    /* ---- Discrete Outputs ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, enable_reg_addr, enable_bit,"
        "       status_reg_addr, status_bit"
        " FROM config_discrete_out ORDER BY sequence_no"));

    r = 0;
    while (q.next()) {
        DoutParam p;
        p.name       = q.value(0).toString();
        p.enAddr     = static_cast<U16BIT>(q.value(1).toString().toUInt(nullptr, 16));
        p.enBit      = static_cast<U8BIT> (q.value(2).toInt());
        p.statusAddr = static_cast<U16BIT>(q.value(3).toString().toUInt(nullptr, 16));
        p.statusBit  = static_cast<U8BIT> (q.value(4).toInt());
        m_doutParams.append(p);

        m_tblDiscreteOut->insertRow(r);

        QTableWidgetItem *itmName = new QTableWidgetItem(p.name);
        itmName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_tblDiscreteOut->setItem(r, DO_COL_PARAM, itmName);

        const int cr = r;
        QPushButton *btnOn = new QPushButton(QLatin1String("ON"));
        connect(btnOn, &QPushButton::clicked, this, [this, cr]() {
            if (requireAuth(QLatin1String("Enable output ") + m_doutParams.at(cr).name)) {
                execOutputOn(cr);
            }
        });
        m_tblDiscreteOut->setCellWidget(r, DO_COL_ON, btnOn);

        QPushButton *btnOff = new QPushButton(QLatin1String("OFF"));
        connect(btnOff, &QPushButton::clicked, this, [this, cr]() {
            if (requireAuth(QLatin1String("Disable output ") + m_doutParams.at(cr).name)) {
                execOutputOff(cr);
            }
        });
        m_tblDiscreteOut->setCellWidget(r, DO_COL_OFF, btnOff);

        /* Status: LED icon, centred, tooltip "UNKNOWN" until updated */
        QLabel *lblStatus = new QLabel(this);
        lblStatus->setPixmap(*s_ledGrey);
        lblStatus->setAlignment(Qt::AlignCenter);
        lblStatus->setToolTip(QLatin1String("UNKNOWN"));
        m_tblDiscreteOut->setCellWidget(r, DO_COL_STATUS, lblStatus);

        ++r;
    }

    /* ---- Discrete Inputs ---- */
    q.exec(QLatin1String(
        "SELECT parameter_name, status_reg_addr, status_bit"
        " FROM config_discrete_in ORDER BY sequence_no"));

    r = 0;
    while (q.next()) {
        DinParam p;
        p.name       = q.value(0).toString();
        p.statusAddr = static_cast<U16BIT>(q.value(1).toString().toUInt(nullptr, 16));
        p.statusBit  = static_cast<U8BIT> (q.value(2).toInt());
        m_dinParams.append(p);

        m_tblDiscreteIn->insertRow(r);

        QTableWidgetItem *itmName = new QTableWidgetItem(p.name);
        itmName->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        m_tblDiscreteIn->setItem(r, DI_COL_PARAM, itmName);

        /* Status: LED icon, centred, tooltip "UNKNOWN" until updated */
        QLabel *lblStatus = new QLabel(this);
        lblStatus->setPixmap(*s_ledGrey);
        lblStatus->setAlignment(Qt::AlignCenter);
        lblStatus->setToolTip(QLatin1String("UNKNOWN"));
        m_tblDiscreteIn->setCellWidget(r, DI_COL_STATUS, lblStatus);

        ++r;
    }

    m_populated = true;

    /* Tell the Communication layer how many ADC/DAC channels to expect
     * in each health packet so the variable-length frame is parsed correctly. */
    m_wrapper->setChannelCounts(m_adcParams.size(), m_dacParams.size());

    refreshInterlockButtons();
}

/* ------------------------------------------------------------------ */
/* Interlock button helpers                                            */
/* ------------------------------------------------------------------ */

void HomePage::refreshInterlockButtons()
{
    /* Register-read path — used on Read button and after dialog close. */
    for (int i = 0; i < m_adcParams.size(); ++i) {
        if (i >= m_interlockButtons.size()) { break; }

        const AdcParam &p = m_adcParams.at(i);
        QPushButton *btn = m_interlockButtons.at(i);
        if (btn == nullptr) { continue; }

        bool intlkActive = false;
        bool bypassed    = false;
        m_wrapper->getInterlockStatus(p.intlkAddr,  p.intlkBit,  intlkActive);
        m_wrapper->getInterlockStatus(p.bypassAddr, p.bypassBit, bypassed);

        if (!bypassed && !intlkActive) {
            btn->setText(QLatin1String("Interlock"));
            btn->setStyleSheet(
                QLatin1String("background-color: #22a222; color: white; font-weight: bold;"));
        } else if (!bypassed && intlkActive) {
            U16BIT errVal = 0U;
            const S32BIT rc = m_wrapper->getAdcValue(p.errAddr, errVal);
            if (i < m_cachedErrValues.size()) { m_cachedErrValues[i] = errVal; }
            const double errEu = adcToEu(errVal, p.euExpression);
            btn->setText(rc == ERR_SUCCESS ? QString::number(errEu, 'f', 3) : QLatin1String("ERR"));
            btn->setStyleSheet(
                QLatin1String("background-color: #cc2222; color: white; font-weight: bold;"));
        } else if (bypassed && !intlkActive) {
            btn->setText(QLatin1String("Bypass"));
            btn->setStyleSheet(
                QLatin1String("background-color: #ccaa00; color: white; font-weight: bold;"));
        } else { /* bypassed && intlkActive */
            U16BIT errVal = 0U;
            const S32BIT rc = m_wrapper->getAdcValue(p.errAddr, errVal);
            if (i < m_cachedErrValues.size()) { m_cachedErrValues[i] = errVal; }
            const double errEu = adcToEu(errVal, p.euExpression);
            btn->setText(rc == ERR_SUCCESS ? QString::number(errEu, 'f', 3) : QLatin1String("ERR"));
            btn->setStyleSheet(
                QLatin1String("background-color: #882299; color: white; font-weight: bold;"));
        }
    }
}

void HomePage::applyInterlockStates(quint16 intlkStatus, quint16 bypassStatus)
{
    for (int i = 0; i < m_adcParams.size(); ++i) {
        if (i >= m_interlockButtons.size()) { break; }
        QPushButton *btn = m_interlockButtons.at(i);
        if (!btn) { continue; }

        const AdcParam  &p           = m_adcParams.at(i);
        /* Bit positions are 1-indexed in the DB; subtract 1 for the bitmask shift. */
        const unsigned   intlkBitPos  = (static_cast<unsigned>(p.intlkBit)  > 0U)
                                        ? static_cast<unsigned>(p.intlkBit)  - 1U : 0U;
        const unsigned   bypassBitPos = (static_cast<unsigned>(p.bypassBit) > 0U)
                                        ? static_cast<unsigned>(p.bypassBit) - 1U : 0U;
        const bool intlkActive = (intlkBitPos  < 16U) && (((intlkStatus      >> intlkBitPos)  & 1U) != 0U);
        const bool bypassed    = (bypassBitPos < 16U) && (((bypassStatus     >> bypassBitPos) & 1U) != 0U);
        const bool wasActive   = (intlkBitPos  < 16U) && (((m_prevIntlkStatus >> intlkBitPos)  & 1U) != 0U);

        /* Cache error value on rising edge of interlock activation. */
        if (intlkActive && !wasActive && i < m_cachedErrValues.size()) {
            U16BIT errVal = 0U;
            if (m_wrapper->getAdcValue(m_adcParams.at(i).errAddr, errVal) == ERR_SUCCESS) {
                m_cachedErrValues[i] = errVal;
            }
        } else if (!intlkActive && i < m_cachedErrValues.size()) {
            m_cachedErrValues[i] = 0U;
        }

        if (!bypassed && !intlkActive) {
            /* State 1 — normal: Green "Interlock" */
            btn->setText(QLatin1String("Interlock"));
            btn->setStyleSheet(
                QLatin1String("background-color: #22a222; color: white; font-weight: bold;"));
        } else if (!bypassed && intlkActive) {
            /* State 2 — fault: Red <error value> */
            const quint16 ev = (i < m_cachedErrValues.size()) ? m_cachedErrValues.at(i) : 0U;
            btn->setText(ev > 0U ? QString::number(ev) : QLatin1String("ERR"));
            btn->setStyleSheet(
                QLatin1String("background-color: #cc2222; color: white; font-weight: bold;"));
        } else if (bypassed && !intlkActive) {
            /* State 3 — bypass: Yellow "Bypass" */
            btn->setText(QLatin1String("Bypass"));
            btn->setStyleSheet(
                QLatin1String("background-color: #ccaa00; color: white; font-weight: bold;"));
        } else {
            /* State 4 — bypass + fault: Purple <error value> */
            const quint16 ev = (i < m_cachedErrValues.size()) ? m_cachedErrValues.at(i) : 0U;
            btn->setText(ev > 0U ? QString::number(ev) : QLatin1String("ERR"));
            btn->setStyleSheet(
                QLatin1String("background-color: #882299; color: white; font-weight: bold;"));
        }
    }

    m_prevIntlkStatus = intlkStatus;
}

/* ------------------------------------------------------------------ */
/* LED status helpers                                                  */
/* ------------------------------------------------------------------ */

void HomePage::applyDinStatus(quint16 dinStatus)
{
    for (int i = 0; i < m_dinParams.size(); ++i) {
        if (QLabel *lbl = qobject_cast<QLabel *>(
                m_tblDiscreteIn->cellWidget(i, DI_COL_STATUS))) {
            /* status_bit is 1-indexed in the DB; shift by (bit-1). */
            const unsigned bitPos =
                (static_cast<unsigned>(m_dinParams.at(i).statusBit) > 0U)
                ? static_cast<unsigned>(m_dinParams.at(i).statusBit) - 1U : 0U;
            const bool active = (bitPos < 16U) && (((dinStatus >> bitPos) & 1U) != 0U);
            lbl->setPixmap(active ? *s_ledGreen : *s_ledGrey);
            lbl->setToolTip(active ? QLatin1String("ON") : QLatin1String("OFF"));
        }
    }
}

void HomePage::applyDoutStatus(quint16 doutStatus)
{
    for (int i = 0; i < m_doutParams.size(); ++i) {
        if (QLabel *lbl = qobject_cast<QLabel *>(
                m_tblDiscreteOut->cellWidget(i, DO_COL_STATUS))) {
            /* status_bit is 1-indexed in the DB; shift by (bit-1). */
            const unsigned bitPos =
                (static_cast<unsigned>(m_doutParams.at(i).statusBit) > 0U)
                ? static_cast<unsigned>(m_doutParams.at(i).statusBit) - 1U : 0U;
            const bool active = (bitPos < 16U) && (((doutStatus >> bitPos) & 1U) != 0U);
            lbl->setPixmap(active ? *s_ledGreen : *s_ledGrey);
            lbl->setToolTip(active ? QLatin1String("ON") : QLatin1String("OFF"));
        }
    }
}

void HomePage::refreshStatusLeds()
{
    if (m_ledConfigPort) {
        bool open = false;
        m_wrapper->getLastError(); /* trigger status check */
        /* Use port status if available; assume open in simulation. */
#ifdef DP_SIMULATION
        open = true;
#else
        /* getPortStatus not exposed via ProductWrapper; use acqThread running as proxy. */
        open = m_acqThread->isRunning();
#endif
        m_ledConfigPort->setPixmap(open ? *s_ledGreen : *s_ledRed);
    }
    if (m_ledAcqStatus) {
        m_ledAcqStatus->setPixmap(
            m_acqThread->isRunning() ? *s_ledGreen : *s_ledGrey);
    }
}

/* ------------------------------------------------------------------ */
/* Role / auth helpers                                                 */
/* ------------------------------------------------------------------ */

bool HomePage::isAdmin() const
{
    return m_username.compare(QLatin1String("admin"),     Qt::CaseInsensitive) == 0 ||
           m_username.compare(QLatin1String("developer"), Qt::CaseInsensitive) == 0;
}

bool HomePage::requireAuth(const QString &actionDescription)
{
    if (isAdmin()) { return true; }
    AuthDialog dlg(actionDescription, this);
    return (dlg.exec() == QDialog::Accepted);
}

/* ------------------------------------------------------------------ */
/* Per-row action executors                                            */
/* ------------------------------------------------------------------ */

void HomePage::execSysConfigFetch(int row)
{
    if (row >= m_dacParams.size()) { return; }

    U16BIT val = 0U;
    const S32BIT rc = m_wrapper->readRegister(m_dacParams.at(row).setAddr, val);

    if (QSpinBox *spb = qobject_cast<QSpinBox *>(m_tblSysConfig->cellWidget(row, SC_COL_SETVAL))) {
        if (rc == ERR_SUCCESS) {
            spb->setValue(static_cast<int>(val));
            spb->setStyleSheet(QLatin1String("color: #0055cc; font-weight: bold;"));
        }
    }
}

void HomePage::execSysConfigWrite(int row)
{
    if (row >= m_dacParams.size()) { return; }

    const QSpinBox *spb =
        qobject_cast<const QSpinBox *>(m_tblSysConfig->cellWidget(row, SC_COL_SETVAL));
    if (!spb) { return; }

    const U16BIT val = static_cast<U16BIT>(spb->value());
    m_wrapper->updateDacValue(m_dacParams.at(row).setAddr, val);
}

void HomePage::execOutputOn(int row)
{
    if (row >= m_doutParams.size()) { return; }
    const S32BIT rc =
        m_wrapper->enableOutput(m_doutParams.at(row).enAddr, m_doutParams.at(row).enBit);
    if (QLabel *lbl = qobject_cast<QLabel *>(m_tblDiscreteOut->cellWidget(row, DO_COL_STATUS))) {
        lbl->setPixmap(rc == ERR_SUCCESS ? *s_ledGreen : *s_ledRed);
        lbl->setToolTip(rc == ERR_SUCCESS ? QLatin1String("ON") : QLatin1String("ERROR"));
    }
}

void HomePage::execOutputOff(int row)
{
    if (row >= m_doutParams.size()) { return; }
    const S32BIT rc =
        m_wrapper->disableOutput(m_doutParams.at(row).enAddr, m_doutParams.at(row).enBit);
    if (QLabel *lbl = qobject_cast<QLabel *>(m_tblDiscreteOut->cellWidget(row, DO_COL_STATUS))) {
        lbl->setPixmap(rc == ERR_SUCCESS ? *s_ledGrey : *s_ledRed);
        lbl->setToolTip(rc == ERR_SUCCESS ? QLatin1String("OFF") : QLatin1String("ERROR"));
    }
}

void HomePage::execDacEnable(int row)
{
    if (row >= m_dacParams.size()) { return; }
    m_wrapper->enableDac(m_dacParams.at(row).enAddr, m_dacParams.at(row).enBit);
}

void HomePage::execDacDisable(int row)
{
    if (row >= m_dacParams.size()) { return; }
    m_wrapper->disableDac(m_dacParams.at(row).enAddr, m_dacParams.at(row).enBit);
}

void HomePage::execDacFetch(int row)
{
    if (row >= m_dacParams.size()) { return; }
    U16BIT val = 0U;
    const S32BIT rc = m_wrapper->readRegister(m_dacParams.at(row).setAddr, val);
    if (QLabel *lbl = qobject_cast<QLabel *>(m_tblAnalogOut->cellWidget(row, AO_COL_VALUE))) {
        if (rc == ERR_SUCCESS) {
            lbl->setText(QString("0x%1").arg(val, 4, 16, QChar('0')).toUpper());
            lbl->setStyleSheet(QLatin1String("color: #0055cc; font-weight: bold;"));
        } else {
            lbl->setText(QLatin1String("ERR"));
            lbl->setStyleSheet(QString());
        }
    }
}

void HomePage::openInterlockDialog(int row)
{
    if (row >= m_adcParams.size()) { return; }
    const AdcParam &p = m_adcParams.at(row);

    InterlockDialog dlg(p.name, p.minimum, p.maximum,
                        p.obsAddr, p.euExpression,
                        p.resetAddr,  p.resetBit,
                        p.bypassAddr, p.bypassBit,
                        p.intlkAddr,  p.intlkBit,
                        p.errAddr,
                        m_wrapper, m_username, this);
    dlg.exec();

    /* Refresh the PD value cell and interlock button for this row after dialog closes. */
    U16BIT val = 0U;
    const S32BIT rc = m_wrapper->getAdcValue(p.obsAddr, val);
    if (QTableWidgetItem *itm = m_tblParamDisplay->item(row, PD_COL_VALUE)) {
        itm->setText(rc == ERR_SUCCESS
            ? QString::number(adcToEu(val, p.euExpression), 'f', 3)
            : QLatin1String("—"));
    }

    /* Re-read interlock/bypass state and refresh this row's button. */
    if (row < m_interlockButtons.size()) {
        QPushButton *btn = m_interlockButtons.at(row);
        bool intlkActive = false;
        bool bypassed    = false;
        m_wrapper->getInterlockStatus(p.intlkAddr,  p.intlkBit,  intlkActive);
        m_wrapper->getInterlockStatus(p.bypassAddr, p.bypassBit, bypassed);

        if (!bypassed && !intlkActive) {
            btn->setText(QLatin1String("Interlock"));
            btn->setStyleSheet(
                QLatin1String("background-color: #22a222; color: white; font-weight: bold;"));
        } else if (!bypassed && intlkActive) {
            U16BIT ev = 0U;
            const S32BIT rc2 = m_wrapper->getAdcValue(p.errAddr, ev);
            if (row < m_cachedErrValues.size()) { m_cachedErrValues[row] = ev; }
            const double errEu = adcToEu(ev, p.euExpression);
            btn->setText(rc2 == ERR_SUCCESS ? QString::number(errEu, 'f', 3) : QLatin1String("ERR"));
            btn->setStyleSheet(
                QLatin1String("background-color: #cc2222; color: white; font-weight: bold;"));
        } else if (bypassed && !intlkActive) {
            btn->setText(QLatin1String("Bypass"));
            btn->setStyleSheet(
                QLatin1String("background-color: #ccaa00; color: white; font-weight: bold;"));
        } else { /* bypassed && intlkActive — FPGA logic error */
            U16BIT ev = 0U;
            const S32BIT rc2 = m_wrapper->getAdcValue(p.errAddr, ev);
            if (row < m_cachedErrValues.size()) { m_cachedErrValues[row] = ev; }
            const double errEu = adcToEu(ev, p.euExpression);
            btn->setText(rc2 == ERR_SUCCESS ? QString::number(errEu, 'f', 3) : QLatin1String("ERR"));
            btn->setStyleSheet(
                QLatin1String("background-color: #882299; color: white; font-weight: bold;"));
        }
    }
}

/* ------------------------------------------------------------------ */
/* Tool bar slots                                                      */
/* ------------------------------------------------------------------ */

void HomePage::onBtnResetClicked()
{
    if (!requireAuth(QLatin1String("Hardware Reset"))) { return; }

    for (int i = 0; i < m_tblParamDisplay->rowCount(); ++i) {
        if (QTableWidgetItem *itm = m_tblParamDisplay->item(i, PD_COL_VALUE)) {
            itm->setText(QLatin1String("—"));
        }
    }
    for (int i = 0; i < m_tblSysConfig->rowCount(); ++i) {
        if (QSpinBox *spb = qobject_cast<QSpinBox *>(m_tblSysConfig->cellWidget(i, SC_COL_SETVAL))) {
            spb->setStyleSheet(QString());
        }
    }
    for (int i = 0; i < m_tblAnalogOut->rowCount(); ++i) {
        if (QLabel *lbl = qobject_cast<QLabel *>(m_tblAnalogOut->cellWidget(i, AO_COL_VALUE))) {
            lbl->setText(QLatin1String("—"));
            lbl->setStyleSheet(QString());
        }
    }

    if (m_lblReadStatus) { m_lblReadStatus->setVisible(false); }
    if (m_lblReadTime)   { m_lblReadTime->setVisible(false); }
    for (int i = 0; i < m_tblDiscreteIn->rowCount(); ++i) {
        if (QLabel *lbl = qobject_cast<QLabel *>(m_tblDiscreteIn->cellWidget(i, DI_COL_STATUS))) {
            lbl->setPixmap(*s_ledGrey);
            lbl->setToolTip(QLatin1String("UNKNOWN"));
        }
    }
    for (int i = 0; i < m_tblDiscreteOut->rowCount(); ++i) {
        if (QLabel *lbl = qobject_cast<QLabel *>(m_tblDiscreteOut->cellWidget(i, DO_COL_STATUS))) {
            lbl->setPixmap(*s_ledGrey);
            lbl->setToolTip(QLatin1String("UNKNOWN"));
        }
    }

    /* Reset interlock buttons to normal state. */
    for (QPushButton *btn : m_interlockButtons) {
        if (btn) {
            btn->setText(QLatin1String("Interlock"));
            btn->setStyleSheet(
                QLatin1String("background-color: #22a222; color: white; font-weight: bold;"));
        }
    }
    m_prevIntlkStatus = 0U;
    m_cachedErrValues.fill(0U);
}

void HomePage::onBtnReadClicked()
{
    if (!m_populated) { populateDocks(); }

    if (m_lblReadStatus) {
        m_lblReadStatus->setText(QLatin1String("Reading..."));
        m_lblReadStatus->setVisible(true);
        repaint(); /* flush "Reading..." to screen before blocking serial calls */
    }

    QElapsedTimer timer;
    timer.start();

    for (int i = 0; i < m_adcParams.size(); ++i) {
        U16BIT val = 0U;
        const S32BIT rc = m_wrapper->getAdcValue(m_adcParams.at(i).obsAddr, val);
        if (QTableWidgetItem *itm = m_tblParamDisplay->item(i, PD_COL_VALUE)) {
            if (rc == ERR_SUCCESS) {
                const double eu = adcToEu(val, m_adcParams.at(i).euExpression);
                itm->setText(QString::number(eu, 'f', 3));
            } else {
                itm->setText(QLatin1String("ERR"));
            }
        }
    }

    for (int i = 0; i < m_dacParams.size(); ++i) {
        execSysConfigFetch(i);
        execDacFetch(i);
    }

    for (int i = 0; i < m_dinParams.size(); ++i) {
        bool active = false;
        const S32BIT rc =
            m_wrapper->getInputStatus(m_dinParams.at(i).statusAddr,
                                      m_dinParams.at(i).statusBit, active);
        if (QLabel *lbl = qobject_cast<QLabel *>(m_tblDiscreteIn->cellWidget(i, DI_COL_STATUS))) {
            if (rc == ERR_SUCCESS) {
                lbl->setPixmap(active ? *s_ledGreen : *s_ledGrey);
                lbl->setToolTip(active ? QLatin1String("ON") : QLatin1String("OFF"));
            } else {
                lbl->setPixmap(*s_ledRed);
                lbl->setToolTip(QLatin1String("ERROR"));
            }
        }
    }

    for (int i = 0; i < m_doutParams.size(); ++i) {
        bool on = false;
        const S32BIT rc =
            m_wrapper->getOutputStatus(m_doutParams.at(i).statusAddr,
                                       m_doutParams.at(i).statusBit, on);
        if (QLabel *lbl = qobject_cast<QLabel *>(m_tblDiscreteOut->cellWidget(i, DO_COL_STATUS))) {
            if (rc == ERR_SUCCESS) {
                lbl->setPixmap(on ? *s_ledGreen : *s_ledGrey);
                lbl->setToolTip(on ? QLatin1String("ON") : QLatin1String("OFF"));
            } else {
                lbl->setPixmap(*s_ledRed);
                lbl->setToolTip(QLatin1String("ERROR"));
            }
        }
    }

    refreshInterlockButtons();

    const qint64 elapsedMs = timer.elapsed();
    if (m_lblReadStatus) { m_lblReadStatus->setVisible(false); }
    if (m_lblReadTime) {
        m_lblReadTime->setText(
            QString("Read@%1mS").arg(elapsedMs));
        m_lblReadTime->setVisible(true);
    }
}

void HomePage::onBtnStartAcqClicked()
{
    if (m_acqThread->isRunning()) { return; }
    m_btnStartAcq->setEnabled(false);
    m_btnStopAcq->setEnabled(true);
    m_acqThread->start();
    refreshStatusLeds();
}

void HomePage::onBtnStopAcqClicked()
{
    if (!m_acqThread->isRunning()) { return; }
    m_acqThread->requestStop();
    m_acqThread->wait(3000);
    m_btnStartAcq->setEnabled(true);
    m_btnStopAcq->setEnabled(false);
    refreshStatusLeds();
}

void HomePage::onHealthDataReceived(HealthPacket packet)
{
    /* Update Parameter Display with engineering values for each ADC channel.
     * Raw 12-bit count → voltage = raw * 2.5 / 4095 → EU via eu_expression. */
    for (int i = 0; i < m_adcParams.size(); ++i) {
        if (i >= packet.adcValues.size()) { break; }
        if (QTableWidgetItem *itm = m_tblParamDisplay->item(i, PD_COL_VALUE)) {
            const double eu = adcToEu(packet.adcValues.at(i),
                                      m_adcParams.at(i).euExpression);
            itm->setText(QString::number(eu, 'f', 3));
        }
    }

    applyDinStatus(packet.discreteInStatus);
    applyDoutStatus(packet.discreteOutStatus);
}

void HomePage::onAcquisitionError(S32BIT errorCode)
{
    Q_UNUSED(errorCode)
}

void HomePage::onResetLayoutClicked()
{
    if (!m_defaultDockState.isEmpty()) {
        restoreState(m_defaultDockState);
    }
}
