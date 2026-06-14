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
#include <QFrame>

/* ------------------------------------------------------------------ */
/* Construction                                                        */
/* ------------------------------------------------------------------ */

InterlockDialog::InterlockDialog(const QString &paramName,
                                 double minimum, double maximum,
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
    , m_lblMinThreshold(new QLabel(QString::number(minimum), this))
    , m_lblMaxThreshold(new QLabel(QString::number(maximum), this))
    , m_btnReset(new QPushButton(QLatin1String("Reset"), this))
    , m_btnBypass(new QPushButton(QLatin1String("Enable Bypass"), this))
{
    setWindowTitle(paramName + QLatin1String(" — Interlock"));
    setModal(true);
    setMinimumWidth(360);

    /* Status group — Current Status, Error Value, Min/Max Threshold. */
    QGroupBox   *grpStatus    = new QGroupBox(QLatin1String("Status"), this);
    QFormLayout *statusLayout = new QFormLayout(grpStatus);
    statusLayout->setRowWrapPolicy(QFormLayout::DontWrapRows);
    statusLayout->setLabelAlignment(Qt::AlignRight);
    statusLayout->addRow(QLatin1String("Current Status:"),    m_lblCurrentStatus);
    statusLayout->addRow(QLatin1String("Error Value:"),       m_lblErrorValue);
    statusLayout->addRow(QLatin1String("Minimum Threshold:"), m_lblMinThreshold);
    statusLayout->addRow(QLatin1String("Maximum Threshold:"), m_lblMaxThreshold);

    /* Control buttons row. */
    QHBoxLayout *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_btnReset);
    btnRow->addWidget(m_btnBypass);

    /* Close button. */
    QPushButton *btnClose = new QPushButton(QLatin1String("Close"), this);
    QHBoxLayout *closeRow = new QHBoxLayout;
    closeRow->addStretch();
    closeRow->addWidget(btnClose);

    QFrame *sep = new QFrame(this);
    sep->setFrameShape(QFrame::HLine);
    sep->setFrameShadow(QFrame::Sunken);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(8);
    root->addWidget(grpStatus);
    root->addLayout(btnRow);
    root->addWidget(sep);
    root->addLayout(closeRow);

    connect(m_btnReset,  &QPushButton::clicked, this, &InterlockDialog::onResetClicked);
    connect(m_btnBypass, &QPushButton::clicked, this, &InterlockDialog::onBypassClicked);
    connect(btnClose,    &QPushButton::clicked, this, &QDialog::accept);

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
        m_wrapper->getInterlockStatus(m_intlkAddr, m_intlkBit, active);
        m_wrapper->getInterlockStatus(m_bypassAddr, m_bypassBit, bypassed);
    }

    m_bypassed = bypassed;

    /* Current Status */
    if (active) {
        m_lblCurrentStatus->setText(
            QLatin1String("<b><font color='red'>ACTIVE</font></b>"));
    } else {
        m_lblCurrentStatus->setText(
            QLatin1String("<b><font color='green'>CLEAR</font></b>"));
    }
    m_lblCurrentStatus->setTextFormat(Qt::RichText);

    /* Error Value — only meaningful when interlock is active. */
    if (active && m_wrapper) {
        U16BIT errVal = 0U;
        const S32BIT rc = m_wrapper->getAdcValue(m_errAddr, errVal);
        m_lblErrorValue->setText(
            rc == ERR_SUCCESS
            ? QString::number(errVal)
            : QLatin1String("—"));
    } else {
        m_lblErrorValue->setText(QLatin1String("—"));
    }

    /* Threshold labels are static but refresh to stay consistent. */
    m_lblMinThreshold->setText(QString::number(m_minimum));
    m_lblMaxThreshold->setText(QString::number(m_maximum));

    /* Bypass button label. */
    m_btnBypass->setText(m_bypassed
        ? QLatin1String("Disable Bypass")
        : QLatin1String("Enable Bypass"));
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
    if (!requireAuth(m_bypassed
            ? QLatin1String("Disable Bypass")
            : QLatin1String("Enable Bypass"))) {
        return;
    }
    if (m_wrapper) {
        if (m_bypassed) {
            m_wrapper->disableBypass(m_bypassAddr, m_bypassBit);
        } else {
            m_wrapper->enableBypass(m_bypassAddr, m_bypassBit);
        }
    }
    refreshStatus();
}
