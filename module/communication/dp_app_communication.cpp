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
#include <cstdlib>
#include <ctime>
#include <vector>

/* ------------------------------------------------------------------ */
/* Protocol constants                                                   */
/* ------------------------------------------------------------------ */

static constexpr U8BIT  FRAME_START      = 0xA5U;
static constexpr U8BIT  ACK_BYTE         = 0x50U;

static constexpr U32BIT WRITE_FRAME_LEN  = 6U;
static constexpr U32BIT READ_CMD_LEN     = 4U;
static constexpr U32BIT READ_RESP_LEN    = 3U;

/* Health frame:  2 (hdr) + 2 (boardId) + N_ADC*2 + N_DAC*2 + 8 (status) + 2 (chk) */
/* Checksum covers all bytes except the final 2 checksum bytes.                       */

static constexpr U16BIT ADC_MAX_COUNT    = 0x0FFFU; /* 12-bit resolution */
static constexpr double ADC_REF_VOLTAGE  = 2.5;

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
    U16BIT      m_boardId;
    int         m_nAdc; /**< Number of ADC channels in the health frame. */
    int         m_nDac; /**< Number of DAC channels in the health frame. */

#ifdef DP_SIMULATION
    U16BIT      m_simRegs[SIM_REG_COUNT];
#endif

    Impl()
        : m_lastError(ERR_SUCCESS)
        , m_boardId(0U)
        , m_nAdc(1)
        , m_nDac(1)
    {
#ifdef DP_SIMULATION
        std::memset(m_simRegs, 0, sizeof(m_simRegs));
        std::srand(static_cast<unsigned>(std::time(nullptr)));
#endif
    }
};

/* ------------------------------------------------------------------ */
/* Static helpers                                                       */
/* ------------------------------------------------------------------ */

/** XOR checksum of the first @p len bytes of @p data (config port). */
static U8BIT computeChecksumXor(const U8BIT *data, U32BIT len)
{
    U8BIT chk = 0U;
    for (U32BIT i = 0U; i < len; ++i) {
        chk ^= data[i];
    }
    return chk;
}

/** 16-bit unsigned sum of the first @p len bytes (health frame checksum). */
static U16BIT computeChecksum16(const U8BIT *data, U32BIT len)
{
    U16BIT chk = 0U;
    for (U32BIT i = 0U; i < len; ++i) {
        chk = static_cast<U16BIT>(chk + static_cast<U16BIT>(data[i]));
    }
    return chk;
}

/**
 * Reads exactly @p len bytes into @p buffer, looping on partial reads.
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
/* Configuration                                                        */
/* ------------------------------------------------------------------ */

void Communication::setBoardId(U16BIT boardId)
{
    m_impl->m_boardId = boardId;
}

void Communication::setChannelCounts(int nAdc, int nDac)
{
    m_impl->m_nAdc = (nAdc > 0) ? nAdc : 1;
    m_impl->m_nDac = (nDac > 0) ? nDac : 1;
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
    frame[5] = computeChecksumXor(frame, 5U);

#ifdef DP_SIMULATION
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
    cmd[3] = computeChecksumXor(cmd, 3U);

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

S32BIT Communication::readHealth(HealthPacket &frame)
{
    frame = HealthPacket{};

    const U32BIT nAdc    = static_cast<U32BIT>(m_impl->m_nAdc);
    const U32BIT nDac    = static_cast<U32BIT>(m_impl->m_nDac);
    /* dataLen: all bytes covered by the 16-bit checksum (everything except the 2 chk bytes) */
    const U32BIT dataLen = 2U + 2U + nAdc * 2U + nDac * 2U + 8U;
    const U32BIT frmLen  = dataLen + 2U;

    std::vector<U8BIT> pkt(frmLen, 0U);

#ifdef DP_SIMULATION
    /*
     * Synthesise a valid variable-length health packet with the configured board ID
     * and realistic random values. The packet is then validated through the same
     * path as real hardware.
     */
    pkt[0] = 0xA5U;
    pkt[1] = 0xA5U;

    /* Board ID */
    pkt[2] = static_cast<U8BIT>(m_impl->m_boardId & 0x00FFU);
    pkt[3] = static_cast<U8BIT>(m_impl->m_boardId >> 8U);

    /* ADC values: 12-bit random counts (0..0x0FFF) */
    for (U32BIT k = 0U; k < nAdc; ++k) {
        const U16BIT simAdc = static_cast<U16BIT>(
            std::rand() & static_cast<int>(ADC_MAX_COUNT));
        const U32BIT base = 4U + k * 2U;
        pkt[base]      = static_cast<U8BIT>(simAdc & 0x00FFU);
        pkt[base + 1U] = static_cast<U8BIT>(simAdc >> 8U);
    }

    /* DAC values: 12-bit random counts (0..0x0FFF) */
    const U32BIT dacStart = 4U + nAdc * 2U;
    for (U32BIT k = 0U; k < nDac; ++k) {
        const U16BIT simDac = static_cast<U16BIT>(
            std::rand() & static_cast<int>(ADC_MAX_COUNT));
        const U32BIT base = dacStart + k * 2U;
        pkt[base]      = static_cast<U8BIT>(simDac & 0x00FFU);
        pkt[base + 1U] = static_cast<U8BIT>(simDac >> 8U);
    }

    /* Fixed status fields */
    const U32BIT fixedStart = 4U + nAdc * 2U + nDac * 2U;

    /* Interlock: ~10% chance of random low bits being set */
    const U16BIT simIntlk =
        ((std::rand() % 10) == 0)
        ? static_cast<U16BIT>(std::rand() & 0x000FU)
        : 0U;
    pkt[fixedStart]      = static_cast<U8BIT>(simIntlk & 0x00FFU);
    pkt[fixedStart + 1U] = static_cast<U8BIT>(simIntlk >> 8U);

    /* Bypass: ~5% chance of random low bits being set */
    const U16BIT simBypass =
        ((std::rand() % 20) == 0)
        ? static_cast<U16BIT>(std::rand() & 0x000FU)
        : 0U;
    pkt[fixedStart + 2U] = static_cast<U8BIT>(simBypass & 0x00FFU);
    pkt[fixedStart + 3U] = static_cast<U8BIT>(simBypass >> 8U);

    /* Discrete inputs: random lower byte (realistic 8-channel DI) */
    const U16BIT simDin = static_cast<U16BIT>(std::rand() & 0x00FFU);
    pkt[fixedStart + 4U] = static_cast<U8BIT>(simDin & 0x00FFU);
    pkt[fixedStart + 5U] = static_cast<U8BIT>(simDin >> 8U);

    /* Discrete outputs: random lower byte */
    const U16BIT simDout = static_cast<U16BIT>(std::rand() & 0x00FFU);
    pkt[fixedStart + 6U] = static_cast<U8BIT>(simDout & 0x00FFU);
    pkt[fixedStart + 7U] = static_cast<U8BIT>(simDout >> 8U);

    /* 16-bit checksum over all dataLen bytes */
    const U16BIT simChk = computeChecksum16(pkt.data(), dataLen);
    pkt[frmLen - 2U] = static_cast<U8BIT>(simChk & 0x00FFU);
    pkt[frmLen - 1U] = static_cast<U8BIT>(simChk >> 8U);

    /* Fall through to validation to exercise same code as real path. */

#else  /* DP_SIMULATION not defined */

    const S32BIT ret = readExact(m_impl->m_healthPort, pkt.data(), frmLen);
    if (ret != ERR_SUCCESS) {
        m_impl->m_lastError = ret;
        return ret;
    }

#endif /* DP_SIMULATION */

    /* Validate header: A5 A5 */
    if (pkt[0] != 0xA5U || pkt[1] != 0xA5U) {
        m_impl->m_lastError = ERR_INVALID_RESPONSE;
        return ERR_INVALID_RESPONSE;
    }

    /* Validate board ID */
    const U16BIT boardIdRx = static_cast<U16BIT>(
        static_cast<U16BIT>(pkt[2]) |
        (static_cast<U16BIT>(pkt[3]) << 8U));

    if (boardIdRx != m_impl->m_boardId) {
        m_impl->m_lastError = ERR_INVALID_RESPONSE;
        return ERR_INVALID_RESPONSE;
    }

    /* Validate 16-bit checksum over all dataLen bytes */
    const U16BIT chkRx = static_cast<U16BIT>(
        static_cast<U16BIT>(pkt[frmLen - 2U]) |
        (static_cast<U16BIT>(pkt[frmLen - 1U]) << 8U));

    if (computeChecksum16(pkt.data(), dataLen) != chkRx) {
        m_impl->m_lastError = ERR_CHECKSUM;
        return ERR_CHECKSUM;
    }

    /* Board ID */
    frame.boardId = boardIdRx;

    /* ADC values */
    frame.adcValues.resize(static_cast<int>(nAdc));
    for (U32BIT k = 0U; k < nAdc; ++k) {
        const U32BIT base = 4U + k * 2U;
        frame.adcValues[static_cast<int>(k)] = static_cast<U16BIT>(
            static_cast<U16BIT>(pkt[base]) |
            (static_cast<U16BIT>(pkt[base + 1U]) << 8U));
    }

    /* DAC values */
    const U32BIT dacStart2 = 4U + nAdc * 2U;
    frame.dacValues.resize(static_cast<int>(nDac));
    for (U32BIT k = 0U; k < nDac; ++k) {
        const U32BIT base = dacStart2 + k * 2U;
        frame.dacValues[static_cast<int>(k)] = static_cast<U16BIT>(
            static_cast<U16BIT>(pkt[base]) |
            (static_cast<U16BIT>(pkt[base + 1U]) << 8U));
    }

    /* Fixed status fields */
    const U32BIT fixedStart2 = 4U + nAdc * 2U + nDac * 2U;
    frame.interlockStatus  = static_cast<U16BIT>(
        static_cast<U16BIT>(pkt[fixedStart2])      |
        (static_cast<U16BIT>(pkt[fixedStart2 + 1U]) << 8U));
    frame.bypassStatus     = static_cast<U16BIT>(
        static_cast<U16BIT>(pkt[fixedStart2 + 2U]) |
        (static_cast<U16BIT>(pkt[fixedStart2 + 3U]) << 8U));
    frame.discreteInStatus = static_cast<U16BIT>(
        static_cast<U16BIT>(pkt[fixedStart2 + 4U]) |
        (static_cast<U16BIT>(pkt[fixedStart2 + 5U]) << 8U));
    frame.discreteOutStatus = static_cast<U16BIT>(
        static_cast<U16BIT>(pkt[fixedStart2 + 6U]) |
        (static_cast<U16BIT>(pkt[fixedStart2 + 7U]) << 8U));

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
