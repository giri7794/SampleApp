/**
 * @file dp_app_communication.h
 * @brief Hardware communication layer.
 *
 * Manages two serial ports against a fixed binary protocol:
 *
 *   Configuration port — register read/write over a command/response frame.
 *   Health monitoring port — receive-only periodic health packet.
 *
 * Frame formats
 * -------------
 * Config write TX : A5 ADDR_L ADDR_H DATA_L DATA_H CHK
 * Config write RX : 50
 * Config read  TX : A5 ADDR_L ADDR_H CHK
 * Config read  RX : 50 DATA_L DATA_H
 * Health       RX : A5 A5 BoardId_L BoardId_H
 *                   ADC1_L ADC1_H ... ADCN_L ADCN_H
 *                   DAC1_L DAC1_H ... DACM_L DACM_H
 *                   INTLK_L INTLK_H  BYPASS_L BYPASS_H
 *                   DIN_L DIN_H  DOUT_L DOUT_H
 *                   CHK_L CHK_H   (14+N_ADC*2+N_DAC*2 bytes total)
 *
 * Config checksum: XOR of all preceding bytes.
 * Health checksum: 16-bit unsigned sum of bytes 0-15, transmitted LSB first.
 * Addresses and data are little-endian.
 *
 * Simulation mode
 * ---------------
 * Define DP_SIMULATION at compile time to replace all serial I/O with an
 * in-process register map (256 x U16BIT entries). Port open/close become
 * no-ops. Health packets are synthesised with realistic random values.
 *
 * All public APIs return S32BIT. ERR_SUCCESS (0) indicates success;
 * negative values indicate failure. No exceptions are thrown.
 */

#ifndef DP_APP_COMMUNICATION_H
#define DP_APP_COMMUNICATION_H

#include <memory>
#include <string>

#include "../../common/Types.h"
#include "../../common/ErrorCode.h"
#include "../../common/HealthPacket.h"
#include "../serialport/dp_wrp_serialportpro.h"

/**
 * @class Communication
 * @brief Hardware communication layer over two serial ports.
 *
 * Each instance owns one Configuration port and one Health port.
 * The ports are independent: either may be opened without the other.
 *
 * Typical usage:
 * @code
 *   Communication comm;
 *   comm.setBoardId(0x1D6BU);
 *   comm.openPort(Communication::PortId::Config, "COM3");
 *   comm.openPort(Communication::PortId::Health, "COM4");
 *
 *   U16BIT value = 0U;
 *   comm.writeRegister(0x0010U, 0x1234U);
 *   comm.readRegister (0x0010U, value);
 *
 *   HealthPacket pkt{};
 *   comm.readHealth(pkt);
 * @endcode
 *
 * Not copyable.
 */
class Communication
{
public:

    /**
     * @brief Identifies which of the two managed serial ports to address.
     */
    enum class PortId
    {
        Config, /**< Configuration port — register read/write. */
        Health  /**< Health monitoring port — receive only.    */
    };

    /* ------------------------------------------------------------------ */
    /* Construction / destruction                                           */
    /* ------------------------------------------------------------------ */

    /** @brief Constructs the communication layer with both ports closed. */
    explicit Communication();

    /**
     * @brief Destructor.
     *
     * Closes both ports if they are open before releasing resources.
     */
    ~Communication();

    Communication(const Communication &)            = delete;
    Communication &operator=(const Communication &) = delete;

    /* ------------------------------------------------------------------ */
    /* Port management                                                      */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Opens a serial port for the given role.
     *
     * @param[in] port     Role to assign the port to.
     * @param[in] portName Platform port name (e.g. "COM3" or "/dev/ttyS0").
     * @return ERR_SUCCESS or error code from SerialPort.
     */
    S32BIT openPort(PortId port, const std::string &portName);

    /**
     * @brief Closes the specified port.
     * @param[in] port Port to close.
     * @return ERR_SUCCESS on success, ERR_FAILURE if the OS close fails.
     */
    S32BIT closePort(PortId port);

    /**
     * @brief Applies serial framing settings to the specified port.
     * @param[in] port     Port to configure.
     * @param[in] settings Baud rate, data bits, parity, stop bits, flow control.
     * @return ERR_SUCCESS or error code.
     */
    S32BIT configurePort(PortId port, const SerialPort::Config &settings);

    /**
     * @brief Sets the read/write timeout for the specified port.
     * @param[in] port      Port to configure.
     * @param[in] timeoutMs Timeout in milliseconds.
     * @return ERR_SUCCESS on success, ERR_FAILURE on OS error.
     */
    S32BIT setTimeout(PortId port, U32BIT timeoutMs);

    /* ------------------------------------------------------------------ */
    /* Configuration port operations                                        */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Writes a 16-bit value to a hardware register.
     *
     * TX: A5 ADDR_L ADDR_H DATA_L DATA_H CHK
     * RX: 50
     *
     * @param[in] address Register address (little-endian, 16-bit).
     * @param[in] data    Value to write.
     * @return ERR_SUCCESS or error code.
     */
    S32BIT writeRegister(U16BIT address, U16BIT data);

    /**
     * @brief Reads a 16-bit value from a hardware register.
     *
     * TX: A5 ADDR_L ADDR_H CHK
     * RX: 50 DATA_L DATA_H
     *
     * @param[in]  address Register address.
     * @param[out] data    Receives the register value.
     * @return ERR_SUCCESS or error code.
     */
    S32BIT readRegister(U16BIT address, U16BIT &data);

    /* ------------------------------------------------------------------ */
    /* Health monitoring port operations                                    */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads one variable-length health frame from the Health port.
     *
     * Frame length = 14 + N_ADC*2 + N_DAC*2 bytes (N set via setChannelCounts()).
     * Validates the A5 A5 header, board ID, and 16-bit checksum.
     * On success all HealthPacket fields are populated, including adcValues (N entries)
     * and dacValues (M entries).
     *
     * @param[out] frame  Receives the parsed health packet.
     * @return ERR_SUCCESS          – valid packet received.
     * @return ERR_NOT_OPEN         – Health port is not open.
     * @return ERR_TIMEOUT          – No packet within the configured timeout.
     * @return ERR_READ_FAILED      – Byte read failed.
     * @return ERR_INVALID_RESPONSE – Header or board ID mismatch.
     * @return ERR_CHECKSUM         – Checksum mismatch.
     */
    S32BIT readHealth(HealthPacket &frame);

    /**
     * @brief Configures the number of ADC and DAC channels in the health frame.
     *
     * Must be called before readHealth() whenever the channel count changes
     * (typically after loading the ConfigDatabase at startup).
     * Defaults to 1 ADC channel and 1 DAC channel.
     *
     * @param nAdc  Number of ADC channels (must be >= 1).
     * @param nDac  Number of DAC channels (must be >= 1).
     */
    void setChannelCounts(int nAdc, int nDac);

    /* ------------------------------------------------------------------ */
    /* Configuration                                                        */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Sets the expected board ID used for health frame validation.
     *
     * Must be called before readHealth(). The board ID is embedded in
     * bytes [2-3] of every health frame; packets with a different ID are
     * rejected with ERR_INVALID_RESPONSE.
     *
     * In simulation mode the synthesised packet uses this ID so validation
     * always passes.
     *
     * @param[in] boardId  Board identifier (e.g. 0x1D6B).
     */
    void setBoardId(U16BIT boardId);

    /* ------------------------------------------------------------------ */
    /* Status and diagnostics                                               */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reports whether the specified port is currently open.
     * @param[in]  port   Port to query.
     * @param[out] isOpen Set to true if the port is open, false otherwise.
     * @return ERR_SUCCESS always.
     */
    S32BIT getPortStatus(PortId port, bool &isOpen) const;

    /**
     * @brief Returns the error code stored by the most recent failed operation.
     * @return The last stored error code (ERR_SUCCESS if no error has occurred).
     */
    S32BIT getLastError() const;

private:

    struct Impl;                    /**< Protocol and port implementation. */
    std::unique_ptr<Impl> m_impl;   /**< Opaque implementation handle.    */
};

#endif /* DP_APP_COMMUNICATION_H */
