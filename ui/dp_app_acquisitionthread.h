/**
 * @file dp_app_acquisitionthread.h
 * @brief Continuous health data acquisition thread.
 *
 * Polls ProductWrapper::readHealth() in a loop with a 10 ms inter-sample
 * pause.  Every received packet is logged to a per-session health log file
 * and its contents are emitted via sigHealthDataReceived().
 *
 * The thread runs until requestStop() is called.
 *
 * Typical usage:
 * @code
 *   m_acqThread = new AcquisitionThread(m_wrapper, this);
 *   connect(m_acqThread, &AcquisitionThread::sigHealthDataReceived,
 *           this, &HomePage::onHealthDataReceived);
 *   m_acqThread->start();
 *   ...
 *   m_acqThread->requestStop();
 *   m_acqThread->wait();
 * @endcode
 *
 * The ProductWrapper must outlive the thread.
 * HealthPacket is registered as a Qt metatype at the start of run() so that
 * the queued cross-thread connection works without further setup by the caller.
 */

#ifndef DP_APP_ACQUISITIONTHREAD_H
#define DP_APP_ACQUISITIONTHREAD_H

#include "common/Types.h"
#include "common/HealthPacket.h"

#include <QThread>
#include <QString>
#include <atomic>

class ProductWrapper;

/**
 * @class AcquisitionThread
 * @brief QThread subclass that continuously reads variable-length health packets.
 *
 * Only the Health port of ProductWrapper is accessed from this thread.
 * The Config port (readRegister / writeRegister) must be used from the
 * GUI thread only; no mutex is required between them.
 *
 * Acquisition interval: 10 ms.
 * All received packets are logged to:
 *   Reports/<yyyy-MM-dd>/dp_app_health_<hhmmss>.log
 */
class AcquisitionThread : public QThread
{
    Q_OBJECT

public:
    /**
     * @brief Constructs the thread.
     * @param wrapper  Product wrapper providing readHealth(); must outlive this object.
     * @param parent   Parent QObject (typically HomePage).
     */
    explicit AcquisitionThread(ProductWrapper *wrapper, QObject *parent = nullptr);

    /**
     * @brief Signals the run() loop to exit on the next iteration.
     *
     * Call wait() after requestStop() to ensure the thread has exited
     * before destroying the wrapper or this object.
     */
    void requestStop();

signals:
    /**
     * @brief Emitted on every successful health packet read.
     *
     * Carries the full parsed HealthPacket including variable-length ADC and DAC
     * value arrays. HealthPacket is registered as a Qt metatype inside run() before
     * the first emit; no manual registration by the caller is required.
     *
     * @param packet  Parsed health packet from the most recent frame.
     */
    void sigHealthDataReceived(HealthPacket packet);

    /**
     * @brief Emitted when readHealth() returns a non-success error code.
     * @param errorCode  Error code from Communication.
     */
    void sigAcquisitionError(S32BIT errorCode);

protected:
    /** @brief Entry point: polls readHealth() at 10 ms until m_stop is set. */
    void run() override;

private:
    /** @brief Opens (on first call) and appends one CSV line to the health log. */
    void writeHealthLog(const HealthPacket &pkt);

    /** @brief Builds a timestamped health log file path under Reports/<date>/. */
    QString buildNewHealthLogPath() const;

    static constexpr U32BIT POLL_INTERVAL_MS = 10U; /**< Acquisition interval. */

    ProductWrapper    *m_wrapper;
    std::atomic<bool>  m_stop;
    QString            m_healthLogPath; /**< Log path; empty until first write. */
};

#endif /* DP_APP_ACQUISITIONTHREAD_H */
