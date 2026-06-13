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
 * Health       RX : A5 A5 47 75 DATA CHK
 *
 * Checksum rule: CHK = XOR of every byte in the frame that precedes CHK.
 * Addresses and data are little-endian.
 *
 * Simulation mode
 * ---------------
 * Define DP_SIMULATION at compile time to replace all serial I/O with an
 * in-process register map (256 x U16BIT entries). Port open/close become
 * no-ops. Checksum and protocol framing are still exercised.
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
 *   comm.openPort(Communication::PortId::Config, "COM3");
 *   comm.openPort(Communication::PortId::Health, "COM4");
 *
 *   U16BIT value = 0U;
 *   comm.writeRegister(0x0010U, 0x1234U);
 *   comm.readRegister (0x0010U, value);
 *
 *   U8BIT health = 0U;
 *   comm.readHealth(health);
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
     * The port is opened with SerialPort::DEFAULT_CONFIG unless
     * configurePort() was called beforehand. In simulation mode this
     * call is a no-op and always returns ERR_SUCCESS.
     *
     * @param[in] port     Role to assign the port to.
     * @param[in] portName Platform port name (e.g. "COM3" or "/dev/ttyS0").
     * @return ERR_SUCCESS        – port opened.
     * @return ERR_INVALID_PARAM  – portName is empty.
     * @return ERR_ALREADY_OPEN   – the selected port is already open.
     * @return ERR_PORT_NOT_FOUND – port does not exist on this system.
     * @return ERR_FAILURE        – OS-level open failed.
     */
    S32BIT openPort(PortId port, const std::string &portName);

    /**
     * @brief Closes the specified port.
     *
     * Safe to call when the port is already closed; returns ERR_SUCCESS.
     * In simulation mode this call is a no-op.
     *
     * @param[in] port Port to close.
     * @return ERR_SUCCESS on success, ERR_FAILURE if the OS close fails.
     */
    S32BIT closePort(PortId port);

    /**
     * @brief Applies serial framing settings to the specified port.
     *
     * May be called before or after openPort(). When called before
     * openPort(), the settings are stored and applied at open time.
     *
     * @param[in] port     Port to configure.
     * @param[in] settings Baud rate, data bits, parity, stop bits, flow control.
     * @return ERR_SUCCESS       – settings applied.
     * @return ERR_INVALID_PARAM – dataBits out of range [5, 8].
     * @return ERR_FAILURE       – OS-level configuration failed.
     */
    S32BIT configurePort(PortId port, const SerialPort::Config &settings);

    /**
     * @brief Sets the read/write timeout for the specified port.
     *
     * A timeout of 0 returns immediately with available data (non-blocking).
     * May be called before or after openPort().
     *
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
     * Builds and transmits the write frame, then waits for ACK:
     *   TX: A5 ADDR_L ADDR_H DATA_L DATA_H CHK
     *   RX: 50
     *
     * @param[in] address Register address (little-endian, 16-bit).
     * @param[in] data    Value to write (little-endian, 16-bit).
     * @return ERR_SUCCESS          – ACK received.
     * @return ERR_NOT_OPEN         – Config port is not open.
     * @return ERR_WRITE_FAILED     – Frame transmission failed.
     * @return ERR_TIMEOUT          – No ACK within the configured timeout.
     * @return ERR_READ_FAILED      – ACK read failed.
     * @return ERR_INVALID_RESPONSE – Received byte is not 0x50.
     */
    S32BIT writeRegister(U16BIT address, U16BIT data);

    /**
     * @brief Reads a 16-bit value from a hardware register.
     *
     * Builds and transmits the read frame, then receives the response:
     *   TX: A5 ADDR_L ADDR_H CHK
     *   RX: 50 DATA_L DATA_H
     *
     * @param[in]  address Register address (little-endian, 16-bit).
     * @param[out] data    Receives the register value (assembled from DATA_L, DATA_H).
     * @return ERR_SUCCESS          – Data received and assembled.
     * @return ERR_NOT_OPEN         – Config port is not open.
     * @return ERR_WRITE_FAILED     – Frame transmission failed.
     * @return ERR_TIMEOUT          – No response within the configured timeout.
     * @return ERR_READ_FAILED      – Response read failed.
     * @return ERR_INVALID_RESPONSE – First response byte is not 0x50.
     */
    S32BIT readRegister(U16BIT address, U16BIT &data);

    /* ------------------------------------------------------------------ */
    /* Health monitoring port operations                                    */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads one health packet from the Health port.
     *
     * Reads and validates the fixed 6-byte health frame:
     *   A5 A5 47 75 DATA CHK
     *
     * The 4-byte header and checksum are validated internally.
     * Only the DATA byte is returned to the caller.
     *
     * @param[out] data Receives the payload byte from the health packet.
     * @return ERR_SUCCESS          – Valid packet received; data populated.
     * @return ERR_NOT_OPEN         – Health port is not open.
     * @return ERR_TIMEOUT          – No packet within the configured timeout.
     * @return ERR_READ_FAILED      – Byte read failed.
     * @return ERR_INVALID_RESPONSE – Header bytes or checksum mismatch.
     */
    S32BIT readHealth(U8BIT &data);

    /* ------------------------------------------------------------------ */
    /* Status and diagnostics                                               */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reports whether the specified port is currently open.
     *
     * Safe to call at any time regardless of port state.
     *
     * @param[in]  port   Port to query.
     * @param[out] isOpen Set to true if the port is open, false otherwise.
     * @return ERR_SUCCESS always.
     */
    S32BIT getPortStatus(PortId port, bool &isOpen) const;

    /**
     * @brief Returns the error code stored by the most recent failed operation.
     *
     * Cleared to ERR_SUCCESS after any successful API call.
     *
     * @return The last stored error code (ERR_SUCCESS if no error has occurred).
     */
    S32BIT getLastError() const;

private:

    struct Impl;                    /**< Protocol and port implementation. */
    std::unique_ptr<Impl> m_impl;   /**< Opaque implementation handle.    */
};

#endif /* DP_APP_COMMUNICATION_H */
