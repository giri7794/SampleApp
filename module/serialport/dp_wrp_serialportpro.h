/**
 * @file dp_wrp_serialportpro.h
 * @brief Serial port communication wrapper.
 *
 * Provides a platform-independent serial port interface using only
 * standard C++. The implementation uses Win32 on Windows and POSIX
 * termios on Linux. No Qt dependency at any level.
 *
 * All public APIs return S32BIT. ERR_SUCCESS (0) indicates success;
 * negative values indicate failure. No exceptions are thrown.
 */

#ifndef DP_WRP_SERIALPORTPRO_H
#define DP_WRP_SERIALPORTPRO_H

#include <memory>
#include <string>
#include <vector>

#include "../../common/Types.h"
#include "../../common/ErrorCode.h"

/**
 * @class SerialPort
 * @brief Platform-independent serial port wrapper.
 *
 * Wraps platform serial port APIs behind a single interface.
 * One instance manages one port. The port must be opened before
 * any I/O or configuration call is made.
 *
 * Not copyable. Move semantics are not provided.
 */
class SerialPort
{
public:

    /** @brief Parity modes. */
    enum class Parity
    {
        None,
        Even,
        Odd,
        Mark,
        Space
    };

    /** @brief Stop bit selections. */
    enum class StopBits
    {
        One,
        OneAndHalf,
        Two
    };

    /** @brief Flow control modes. */
    enum class FlowControl
    {
        None,
        Hardware,
        Software
    };

    /**
     * @brief Port configuration parameters.
     *
     * Pass to configure() after the port is opened.
     * Default-initialised to 9600-8-N-1, no flow control.
     */
    struct Config
    {
        U32BIT      baudRate;     /**< Baud rate (e.g. 9600, 115200). */
        U8BIT       dataBits;     /**< Data bits: 5, 6, 7, or 8.      */
        Parity      parity;       /**< Parity mode.                    */
        StopBits    stopBits;     /**< Stop bits.                      */
        FlowControl flowControl;  /**< Flow control mode.              */
    };

    /** @brief Default configuration: 9600-8-N-1, no flow control. */
    static const Config DEFAULT_CONFIG;

    /* ------------------------------------------------------------------ */
    /* Construction / destruction                                           */
    /* ------------------------------------------------------------------ */

    /** @brief Constructs a closed, unconfigured serial port instance. */
    explicit SerialPort();

    /**
     * @brief Destructor.
     *
     * Closes the port if it is currently open before releasing resources.
     */
    ~SerialPort();

    SerialPort(const SerialPort &)            = delete;
    SerialPort &operator=(const SerialPort &) = delete;

    /* ------------------------------------------------------------------ */
    /* Port discovery                                                       */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Returns the names of all serial ports available on the system.
     *
     * @param[out] portList Receives the list of port name strings.
     *                      Cleared before population.
     * @return ERR_SUCCESS on success, ERR_FAILURE if enumeration fails.
     */
    S32BIT getAvailablePorts(std::vector<std::string> &portList);

    /* ------------------------------------------------------------------ */
    /* Port lifecycle                                                       */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Opens a serial port by name.
     *
     * The port is opened with the last configured settings, or with
     * DEFAULT_CONFIG if configure() has not yet been called.
     *
     * @param[in] portName Platform port name (e.g. "COM3" or "/dev/ttyS0").
     * @return ERR_SUCCESS        – port opened successfully.
     * @return ERR_INVALID_PARAM  – portName is empty.
     * @return ERR_ALREADY_OPEN   – port is already open.
     * @return ERR_PORT_NOT_FOUND – port does not exist on this system.
     * @return ERR_FAILURE        – OS-level open failed.
     */
    S32BIT open(const std::string &portName);

    /**
     * @brief Closes the currently open port.
     *
     * Safe to call when the port is already closed; returns ERR_SUCCESS.
     *
     * @return ERR_SUCCESS on success, ERR_FAILURE if the OS close fails.
     */
    S32BIT close();

    /* ------------------------------------------------------------------ */
    /* I/O                                                                  */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads up to @p maxLen bytes from the port into @p buffer.
     *
     * Blocks until at least one byte is received or the read timeout
     * elapses. The number of bytes actually read is written to @p bytesRead.
     *
     * @param[out] buffer    Caller-supplied receive buffer.
     * @param[in]  maxLen    Capacity of @p buffer in bytes.
     * @param[out] bytesRead Number of bytes placed into @p buffer.
     * @return ERR_SUCCESS       – one or more bytes were read.
     * @return ERR_INVALID_PARAM – buffer is nullptr or maxLen is 0.
     * @return ERR_NOT_OPEN      – port is not open.
     * @return ERR_TIMEOUT       – read timeout elapsed with no data.
     * @return ERR_READ_FAILED   – OS-level read error.
     */
    S32BIT read(U8BIT *buffer, U32BIT maxLen, U32BIT &bytesRead);

    /**
     * @brief Writes @p len bytes from @p buffer to the port.
     *
     * Blocks until all bytes are transmitted or the write timeout elapses.
     * The number of bytes actually written is placed in @p bytesWritten.
     *
     * @param[in]  buffer       Data to transmit.
     * @param[in]  len          Number of bytes to write.
     * @param[out] bytesWritten Number of bytes accepted by the driver.
     * @return ERR_SUCCESS       – all bytes were written.
     * @return ERR_INVALID_PARAM – buffer is nullptr or len is 0.
     * @return ERR_NOT_OPEN      – port is not open.
     * @return ERR_TIMEOUT       – write timeout elapsed before completion.
     * @return ERR_WRITE_FAILED  – OS-level write error.
     */
    S32BIT write(const U8BIT *buffer, U32BIT len, U32BIT &bytesWritten);

    /**
     * @brief Discards all pending received data and unsent transmit data.
     *
     * @return ERR_SUCCESS     – buffers cleared.
     * @return ERR_NOT_OPEN    – port is not open.
     * @return ERR_FAILURE     – OS-level flush failed.
     */
    S32BIT flush();

    /* ------------------------------------------------------------------ */
    /* Configuration                                                        */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Applies baud rate, data bits, parity, stop bits, and flow control.
     *
     * May be called before or after open(). When called before open(), the
     * settings are stored and applied when open() is called.
     *
     * @param[in] config Configuration to apply.
     * @return ERR_SUCCESS       – configuration applied.
     * @return ERR_INVALID_PARAM – dataBits is not 5, 6, 7, or 8.
     * @return ERR_FAILURE       – OS-level configuration failed.
     */
    S32BIT configure(const Config &config);

    /**
     * @brief Sets the read and write timeouts.
     *
     * A timeout of 0 means return immediately with whatever data is
     * available (non-blocking). Pass the same value for both to set a
     * single symmetric timeout.
     *
     * @param[in] readTimeoutMs  Read timeout in milliseconds.
     * @param[in] writeTimeoutMs Write timeout in milliseconds.
     * @return ERR_SUCCESS on success, ERR_FAILURE if the OS call fails.
     */
    S32BIT setTimeout(U32BIT readTimeoutMs, U32BIT writeTimeoutMs);

    /* ------------------------------------------------------------------ */
    /* Status and diagnostics                                               */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reports whether the port is currently open.
     *
     * Safe to call at any time regardless of port state.
     *
     * @param[out] isOpen Set to true if the port is open, false otherwise.
     * @return ERR_SUCCESS always.
     */
    S32BIT getStatus(bool &isOpen) const;

    /**
     * @brief Returns the error code stored by the most recent failed operation.
     *
     * Updated by every API call that returns a non-success code. Cleared
     * to ERR_SUCCESS after a successful call. This function itself does
     * not modify the stored error.
     *
     * @return The last stored error code (ERR_SUCCESS if no error has occurred).
     */
    S32BIT getLastError() const;

private:

    struct Impl;                    /**< Platform-specific implementation. */
    std::unique_ptr<Impl> m_impl;   /**< Opaque implementation handle.    */
};

#endif /* DP_WRP_SERIALPORTPRO_H */
