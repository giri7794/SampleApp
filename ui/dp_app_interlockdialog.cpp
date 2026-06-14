/**
 * @file dp_app_interlockdialog.cpp
 * @brief Interlock status and control dialog implementation.
 */

#include "dp_app_interlockdialog.h"
#include "dp_app_authdialog.h"
#include "module/communication/dp_wrp_productpro.h"

#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>

#include <cstdlib>
#include <cmath>

/* ------------------------------------------------------------------ */
/* Local EU expression evaluator (mirrors homepage.cpp implementation) */
/* ------------------------------------------------------------------ */

namespace {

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
        if (*pos == '-') { ++pos; return -parseFactor(); }
        if (*pos == '(') {
            ++pos;
            const double val = parseExpr();
            skipWs();
            if (*pos == ')') { ++pos; } else { ok = false; }
            return val;
        }
        if (*pos == 'x' || *pos == 'X') { ++pos; return xVal; }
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

static double evalEuExpression(const QString &expr, double x)
{
    if (expr.isEmpty()) { return x; }
    const QByteArray utf8 = expr.toUtf8();
    EuParser p(utf8.constData(), x);
    const double result = p.parseExpr();
    return p.ok ? result : x;
}

static double adcToEu(U16BIT raw, const QString &euExpression)
{
    static constexpr double ADC_REF   = 2.5;
    static constexpr double ADC_SCALE = 4095.0;
    const double voltage = static_cast<double>(raw & 0x0FFFU) * ADC_REF / ADC_SCALE;
    return evalEuExpression(euExpression, voltage);
}

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* Construction                                                        */
/* ------------------------------------------------------------------ */

InterlockDialog::InterlockDialog(const QString &paramName,
                                 double minimum, double maximum,
                                 const QString &euExpression,
                                 U16BIT resetAddr,  U8BIT resetBit,
                                 U16BIT bypassAddr, U8BIT bypassBit,
                                 U16BIT intlkAddr,  U8BIT intlkBit,
                                 U16BIT errAddr,
                                 ProductWrapper *wrapper,
                                 const QString  &username,
                                 QWidget        *parent)
    : QDialog(parent)
    , m_wrapper(wrapper)
    , m_username(username)
    , m_minimum(minimum)
    , m_maximum(maximum)
    , m_euExpression(euExpression)
    , m_resetAddr(resetAddr)
    , m_resetBit(resetBit)
    , m_bypassAddr(bypassAddr)
    , m_bypassBit(bypassBit)
    , m_intlkAddr(intlkAddr)
    , m_intlkBit(intlkBit)
    , m_errAddr(errAddr)
    , m_bypassed(false)
    , m_lblCurrentStatus(new QLabel(this))
    , m_lblErrorValue(new QLabel(this))
    , m_btnReset(new QPushButton(QLatin1String("Reset"), this))
    , m_btnBypass(new QPushButton(QLatin1String("Bypass"), this))
{
    setWindowTitle(paramName + QLatin1String(" — Interlock"));
    setModal(true);
    setMinimumWidth(340);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    /* Interlock Limits group */
    QGroupBox   *grpLimits    = new QGroupBox(QLatin1String("Interlock Limits"), this);
    QFormLayout *limitsLayout = new QFormLayout(grpLimits);
    limitsLayout->setLabelAlignment(Qt::AlignRight);
    limitsLayout->addRow(QLatin1String("Lower Limit:"),
                         new QLabel(QString::number(minimum, 'f', 3), this));
    limitsLayout->addRow(QLatin1String("Upper Limit:"),
                         new QLabel(QString::number(maximum, 'f', 3), this));

    /* Status group */
    QGroupBox   *grpStatus    = new QGroupBox(QLatin1String("Status"), this);
    QFormLayout *statusLayout = new QFormLayout(grpStatus);
    statusLayout->setLabelAlignment(Qt::AlignRight);
    statusLayout->addRow(QLatin1String("Current Status:"), m_lblCurrentStatus);
    statusLayout->addRow(QLatin1String("Error Value:"),    m_lblErrorValue);

    /* Control buttons */
    QHBoxLayout *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_btnReset);
    btnRow->addWidget(m_btnBypass);
    btnRow->addStretch();

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);
    root->addWidget(grpLimits);
    root->addWidget(grpStatus);
    root->addLayout(btnRow);

    connect(m_btnReset,  &QPushButton::clicked, this, &InterlockDialog::onResetClicked);
    connect(m_btnBypass, &QPushButton::clicked, this, &InterlockDialog::onBypassClicked);

    refreshStatus();
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

void InterlockDialog::refreshStatus()
{
    bool active   = false;
    bool bypassed = false;

    if (m_wrapper) {
        m_wrapper->getInterlockStatus(m_intlkAddr,  m_intlkBit,  active);
        m_wrapper->getInterlockStatus(m_bypassAddr, m_bypassBit, bypassed);
    }
    m_bypassed = bypassed;

    /* Current Status — interlock active/clear flag. */
    m_lblCurrentStatus->setTextFormat(Qt::RichText);
    m_lblCurrentStatus->setText(active
        ? QLatin1String("<b><font color='red'>Active</font></b>")
        : QLatin1String("<b><font color='green'>Clear</font></b>"));

    /* Error Value — EU value captured at fault; "—" when no interlock. */
    if (active && m_wrapper) {
        U16BIT errRaw = 0U;
        const S32BIT rc = m_wrapper->getAdcValue(m_errAddr, errRaw);
        if (rc == ERR_SUCCESS) {
            m_lblErrorValue->setText(
                QString::number(adcToEu(errRaw, m_euExpression), 'f', 3));
        } else {
            m_lblErrorValue->setText(QLatin1String("—"));
        }
    } else {
        m_lblErrorValue->setText(QLatin1String("—"));
    }

    /* Bypass button label reflects current hardware state. */
    m_btnBypass->setText(m_bypassed
        ? QLatin1String("Un-Bypass")
        : QLatin1String("Bypass"));
}

bool InterlockDialog::requireAuth(const QString &actionDescription)
{
    if (m_username.compare(QLatin1String("admin"),     Qt::CaseInsensitive) == 0 ||
        m_username.compare(QLatin1String("developer"), Qt::CaseInsensitive) == 0) {
        return true;
    }
    AuthDialog dlg(actionDescription, this);
    return (dlg.exec() == QDialog::Accepted);
}

/* ------------------------------------------------------------------ */
/* Slots                                                               */
/* ------------------------------------------------------------------ */

void InterlockDialog::onResetClicked()
{
    if (!requireAuth(QLatin1String("Reset Interlock"))) { return; }
    if (m_wrapper) {
        m_wrapper->resetInterlock(m_resetAddr, m_resetBit);
    }
    refreshStatus();
}

void InterlockDialog::onBypassClicked()
{
    const QString action = m_bypassed
        ? QLatin1String("Disable Bypass")
        : QLatin1String("Enable Bypass");
    if (!requireAuth(action)) { return; }
    if (m_wrapper) {
        if (m_bypassed) {
            m_wrapper->disableBypass(m_bypassAddr, m_bypassBit);
        } else {
            m_wrapper->enableBypass(m_bypassAddr, m_bypassBit);
        }
    }
    refreshStatus();
}
