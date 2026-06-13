/**
 * @file dp_app_communication.cpp
 * @brief Hardware communication layer implementation.
 *
 * Simulation mode: define DP_SIMULATION at compile time.
 * In simulation mode all serial I/O is replaced by an in-process
 * register map. Protocol framing and checksum logic are still exercised.
 */

#include "dp_app_communication.h"
#include <cstring>

/* ------------------------------------------------------------------ */
/* Protocol constants                                                   */
/* ------------------------------------------------------------------ */

static constexpr U8BIT  FRAME_START      = 0xA5U;
static constexpr U8BIT  ACK_BYTE         = 0x50U;
static constexpr U8BIT  HEALTH_BYTE1     = 0xA5U;
static constexpr U8BIT  HEALTH_BYTE2     = 0x47U;
static constexpr U8BIT  HEALTH_BYTE3     = 0x75U;

static constexpr U32BIT WRITE_FRAME_LEN  = 6U;
static constexpr U32BIT READ_CMD_LEN     = 4U;
static constexpr U32BIT READ_RESP_LEN    = 3U;
static constexpr U32BIT HEALTH_FRAME_LEN = 6U;

#ifdef DP_SIMULATION
static constexpr U32BIT SIM_REG_COUNT    = 256U;
#endif

/* ------------------------------------------------------------------ */
/* PIMPL struct                                                         */
/* ------------------------------------------------------------------ */

struct Communication::Impl
{
    SerialPort  m_configPort;
    SerialPort  m_healthPort;
    S32BIT      m_lastError;

#ifdef DP_SIMULATION
    U16BIT      m_simRegs[SIM_REG_COUNT];
    U8BIT       m_simHealthCounter;
#endif

    Impl()
        : m_lastError(ERR_SUCCESS)
#ifdef DP_SIMULATION
        , m_simHealthCounter(0U)
#endif
    {
#ifdef DP_SIMULATION
        std::memset(m_simRegs, 0, sizeof(m_simRegs));
#endif
    }
};

/* ------------------------------------------------------------------ */
/* Static helpers                                                       */
/* ------------------------------------------------------------------ */

/** XOR checksum of the first @p len bytes of @p data. */
static U8BIT computeChecksum(const U8BIT *data, U32BIT len)
{
    U8BIT chk = 0U;
    for (U32BIT i = 0U; i < len; ++i) {
        chk ^= data[i];
    }
    return chk;
}

/**
 * Reads exactly @p len bytes into @p buffer, looping on partial reads.
 * Returns the first non-success error code if a read fails.
 */
static S32BIT readExact(SerialPort &port, U8BIT *buffer, U32BIT len)
{
    U32BIT total = 0U;
    while (total < len) {
        U32BIT n = 0U;
        const S32BIT ret = port.read(buffer + total, len - total, n);
        if (ret != ERR_SUCCESS) { return ret; }
        total += n;
    }
    return ERR_SUCCESS;
}

/**
 * Writes @p len bytes from @p buffer in a single call.
 * SerialPort::write loops internally until all bytes are accepted.
 */
static S32BIT writeExact(SerialPort &port, const U8BIT *buffer, U32BIT len)
{
    U32BIT written = 0U;
    return port.write(buffer, len, written);
}

/* ------------------------------------------------------------------ */
/* Construction / destruction                                           */
/* ------------------------------------------------------------------ */

Communication::Communication()
    : m_impl(new Impl())
{}

Communication::~Communication()
{
    /* SerialPort members close their handles on destruction. */
}

/* ------------------------------------------------------------------ */
/* Port management                                                      */
/* ------------------------------------------------------------------ */

S32BIT Communication::openPort(PortId port, const std::string &portName)
{
#ifdef DP_SIMULATION
    (void)port;
    (void)portName;
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#else
    SerialPort &sp = (port == PortId::Config)
                         ? m_impl->m_configPort
                         : m_impl->m_healthPort;
    const S32BIT ret    = sp.open(portName);
    m_impl->m_lastError = ret;
    return ret;
#endif
}

S32BIT Communication::closePort(PortId port)
{
    SerialPort &sp = (port == PortId::Config)
                         ? m_impl->m_configPort
                         : m_impl->m_healthPort;
    const S32BIT ret    = sp.close();
    m_impl->m_lastError = ret;
    return ret;
}

S32BIT Communication::configurePort(PortId port, const SerialPort::Config &settings)
{
    SerialPort &sp = (port == PortId::Config)
                         ? m_impl->m_configPort
                         : m_impl->m_healthPort;
    const S32BIT ret    = sp.configure(settings);
    m_impl->m_lastError = ret;
    return ret;
}

S32BIT Communication::setTimeout(PortId port, U32BIT timeoutMs)
{
    SerialPort &sp = (port == PortId::Config)
                         ? m_impl->m_configPort
                         : m_impl->m_healthPort;
    const S32BIT ret    = sp.setTimeout(timeoutMs, timeoutMs);
    m_impl->m_lastError = ret;
    return ret;
}

/* ------------------------------------------------------------------ */
/* Configuration port operations                                        */
/* ------------------------------------------------------------------ */

S32BIT Communication::writeRegister(U16BIT address, U16BIT data)
{
    /* Build frame: A5 ADDR_L ADDR_H DATA_L DATA_H CHK */
    U8BIT frame[WRITE_FRAME_LEN];
    frame[0] = FRAME_START;
    frame[1] = static_cast<U8BIT>(address & 0x00FFU);
    frame[2] = static_cast<U8BIT>(address >> 8U);
    frame[3] = static_cast<U8BIT>(data    & 0x00FFU);
    frame[4] = static_cast<U8BIT>(data    >> 8U);
    frame[5] = computeChecksum(frame, 5U);

#ifdef DP_SIMULATION
    /* Address space wraps to 256-entry map via lower byte. */
    const U8BIT idx        = static_cast<U8BIT>(address & 0x00FFU);
    m_impl->m_simRegs[idx] = data;
    m_impl->m_lastError    = ERR_SUCCESS;
    return ERR_SUCCESS;
#else
    S32BIT ret = writeExact(m_impl->m_configPort, frame, WRITE_FRAME_LEN);
    if (ret != ERR_SUCCESS) {
        m_impl->m_lastError = ret;
        return ret;
    }

    U8BIT  ack = 0U;
    U32BIT n   = 0U;
    ret = m_impl->m_configPort.read(&ack, 1U, n);
    if (ret != ERR_SUCCESS) {
        m_impl->m_lastError = ret;
        return ret;
    }
    if (ack != ACK_BYTE) {
        m_impl->m_lastError = ERR_INVALID_RESPONSE;
        return ERR_INVALID_RESPONSE;
    }

    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#endif
}

S32BIT Communication::readRegister(U16BIT address, U16BIT &data)
{
    data = 0U;

    /* Build command: A5 ADDR_L ADDR_H CHK */
    U8BIT cmd[READ_CMD_LEN];
    cmd[0] = FRAME_START;
    cmd[1] = static_cast<U8BIT>(address & 0x00FFU);
    cmd[2] = static_cast<U8BIT>(address >> 8U);
    cmd[3] = computeChecksum(cmd, 3U);

#ifdef DP_SIMULATION
    const U8BIT idx     = static_cast<U8BIT>(address & 0x00FFU);
    data                = m_impl->m_simRegs[idx];
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#else
    S32BIT ret = writeExact(m_impl->m_configPort, cmd, READ_CMD_LEN);
    if (ret != ERR_SUCCESS) {
        m_impl->m_lastError = ret;
        return ret;
    }

    /* Receive: 50 DATA_L DATA_H */
    U8BIT resp[READ_RESP_LEN];
    ret = readExact(m_impl->m_configPort, resp, READ_RESP_LEN);
    if (ret != ERR_SUCCESS) {
        m_impl->m_lastError = ret;
        return ret;
    }
    if (resp[0] != ACK_BYTE) {
        m_impl->m_lastError = ERR_INVALID_RESPONSE;
        return ERR_INVALID_RESPONSE;
    }

    /* Assemble little-endian U16BIT */
    data = static_cast<U16BIT>(
               static_cast<U16BIT>(resp[1]) |
               (static_cast<U16BIT>(resp[2]) << 8U));

    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#endif
}

/* ------------------------------------------------------------------ */
/* Health monitoring port operations                                    */
/* ------------------------------------------------------------------ */

S32BIT Communication::readHealth(U8BIT &data)
{
    data = 0U;

#ifdef DP_SIMULATION
    /* Synthesise a valid health packet; validate it via the same path
       as the real implementation to keep simulation and real code in step. */
    U8BIT pkt[HEALTH_FRAME_LEN];
    pkt[0] = FRAME_START;
    pkt[1] = HEALTH_BYTE1;
    pkt[2] = HEALTH_BYTE2;
    pkt[3] = HEALTH_BYTE3;
    pkt[4] = m_impl->m_simHealthCounter;
    pkt[5] = computeChecksum(pkt, 5U);
    ++m_impl->m_simHealthCounter;
#else
    U8BIT pkt[HEALTH_FRAME_LEN];
    const S32BIT ret = readExact(m_impl->m_healthPort, pkt, HEALTH_FRAME_LEN);
    if (ret != ERR_SUCCESS) {
        m_impl->m_lastError = ret;
        return ret;
    }
#endif

    /* Validate header: A5 A5 47 75 */
    if (pkt[0] != FRAME_START  ||
        pkt[1] != HEALTH_BYTE1 ||
        pkt[2] != HEALTH_BYTE2 ||
        pkt[3] != HEALTH_BYTE3) {
        m_impl->m_lastError = ERR_INVALID_RESPONSE;
        return ERR_INVALID_RESPONSE;
    }

    /* Validate checksum */
    if (computeChecksum(pkt, 5U) != pkt[5]) {
        m_impl->m_lastError = ERR_CHECKSUM;
        return ERR_CHECKSUM;
    }

    data                = pkt[4];
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Status and diagnostics                                               */
/* ------------------------------------------------------------------ */

S32BIT Communication::getPortStatus(PortId port, bool &isOpen) const
{
#ifdef DP_SIMULATION
    (void)port;
    isOpen = true;
    return ERR_SUCCESS;
#else
    if (port == PortId::Config) {
        return m_impl->m_configPort.getStatus(isOpen);
    }
    return m_impl->m_healthPort.getStatus(isOpen);
#endif
}

S32BIT Communication::getLastError() const
{
    return m_impl->m_lastError;
}
