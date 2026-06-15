/**
 * @file dp_app_acquisitionthread.cpp
 * @brief Acquisition thread implementation.
 */

#include "dp_app_acquisitionthread.h"
#include "module/communication/dp_wrp_productpro.h"

#include <QCoreApplication>
#include <QDate>
#include <QTime>
#include <QDir>
#include <QFile>
#include <QTextStream>

/* ------------------------------------------------------------------ */
/* Construction                                                        */
/* ------------------------------------------------------------------ */

AcquisitionThread::AcquisitionThread(ProductWrapper *wrapper, QObject *parent)
    : QThread(parent)
    , m_wrapper(wrapper)
    , m_stop(false)
{
}

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

void AcquisitionThread::requestStop()
{
    m_stop.store(true);
}

/* ------------------------------------------------------------------ */
/* Thread entry point                                                  */
/* ------------------------------------------------------------------ */

void AcquisitionThread::run()
{
    /* Register HealthPacket with Qt's metatype system so that the queued
     * connection to the GUI thread can marshal the struct correctly. */
    qRegisterMetaType<HealthPacket>("HealthPacket");

    m_stop.store(false);
    m_healthLogPath.clear(); /* reset log path for this run */

    while (!m_stop.load()) {
        HealthPacket pkt{};
        const S32BIT rc = m_wrapper->readHealth(pkt);

        if (rc == ERR_SUCCESS) {
            writeHealthLog(pkt);
            emit sigHealthDataReceived(pkt);
        } else {
            emit sigAcquisitionError(rc);
        }

        QThread::msleep(POLL_INTERVAL_MS);
    }
}

/* ------------------------------------------------------------------ */
/* Health log                                                          */
/* ------------------------------------------------------------------ */

QString AcquisitionThread::buildNewHealthLogPath() const
{
    const QString appDir  = QCoreApplication::applicationDirPath();
    const QString dateDir = QDate::currentDate().toString(QLatin1String("yyyy-MM-dd"));
    const QString dir     = appDir + QLatin1String("/Reports/") + dateDir;
    QDir().mkpath(dir);
    const QString ts = QTime::currentTime().toString(QLatin1String("hhmmss"));
    return dir + QLatin1String("/dp_app_health_") + ts + QLatin1String(".log");
}

void AcquisitionThread::writeHealthLog(const HealthPacket &pkt)
{
    if (m_healthLogPath.isEmpty()) {
        m_healthLogPath = buildNewHealthLogPath();
    }

    QFile f(m_healthLogPath);
    if (!f.open(QIODevice::Append | QIODevice::Text)) { return; }

    /* Rotate at 10 MB — open a new file and write the current record into it. */
    if (f.size() > 10LL * 1024LL * 1024LL) {
        f.close();
        m_healthLogPath = buildNewHealthLogPath();
        f.setFileName(m_healthLogPath);
        if (!f.open(QIODevice::Append | QIODevice::Text)) { return; }
    }

    QTextStream out(&f);

    /* Timestamp and board ID */
    out << QTime::currentTime().toString(QLatin1String("hh:mm:ss:zzz"))
        << QLatin1Char(';')
        << QString("0x%1").arg(pkt.boardId, 4, 16, QChar('0')).toUpper();

    /* ADC values — one field per channel (raw 12-bit count in hex) */
    for (int i = 0; i < pkt.adcValues.size(); ++i) {
        out << QLatin1Char(';')
            << QString("0x%1").arg(pkt.adcValues.at(i), 4, 16, QChar('0')).toUpper();
    }

    /* DAC values — one field per channel */
    for (int i = 0; i < pkt.dacValues.size(); ++i) {
        out << QLatin1Char(';')
            << QString("0x%1").arg(pkt.dacValues.at(i), 4, 16, QChar('0')).toUpper();
    }

    /* Fixed status bitmasks */
    out << QLatin1Char(';')
        << QString("0x%1").arg(pkt.interlockStatus,  4, 16, QChar('0')).toUpper()
        << QLatin1Char(';')
        << QString("0x%1").arg(pkt.bypassStatus,     4, 16, QChar('0')).toUpper()
        << QLatin1Char(';')
        << QString("0x%1").arg(pkt.discreteInStatus, 4, 16, QChar('0')).toUpper()
        << QLatin1Char(';')
        << QString("0x%1").arg(pkt.discreteOutStatus,4, 16, QChar('0')).toUpper()
        << QLatin1Char('\n');
}
