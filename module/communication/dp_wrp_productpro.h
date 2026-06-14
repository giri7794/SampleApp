/**
 * @file dp_wrp_productpro.h
 * @brief Product Wrapper — named hardware API that hides raw register access.
 *
 * Wraps the Communication transport layer and provides protocol-independent
 * named operations for ADC, DAC, Discrete Outputs, Discrete Inputs, and
 * Interlock control.
 *
 * Register addresses and bit positions must be supplied by the caller,
 * typically via macros from the auto-generated DP_APP_REGISTERS.h.
 *
 * Bit positions are 1-indexed: bit 1 = LSB (position 0), bit 16 = MSB
 * of a 16-bit register.
 *
 * Read-modify-write operations (setBit / clearBit) are atomic at the
 * wrapper level: a register read followed immediately by a write. No
 * concurrency lock is provided — callers must not call the Config port
 * from two threads simultaneously.
 *
 * Replaces direct use of Communication in all UI modules.
 */

#ifndef DP_WRP_PRODUCTPRO_H
#define DP_WRP_PRODUCTPRO_H

#include "common/Types.h"
#include "common/ErrorCode.h"
#include "common/HealthPacket.h"
#include "module/serialport/dp_wrp_serialportpro.h"

#include <memory>
#include <string>

class Communication;

/**
 * @class ProductWrapper
 * @brief Named hardware API layer over the Communication transport.
 *
 * Owns one Communication instance.  All port management calls delegate
 * directly to the Communication layer.  Register-level operations add
 * bit manipulation (read-modify-write) on top of the raw read/write API.
 *
 * Not copyable.
 */
class ProductWrapper
{
public:
    /** @brief Constructs the wrapper with both ports closed. */
    explicit ProductWrapper();

    /** @brief Destructor — closes both ports before releasing resources. */
    ~ProductWrapper();

    ProductWrapper(const ProductWrapper &)            = delete;
    ProductWrapper &operator=(const ProductWrapper &) = delete;

    /* ------------------------------------------------------------------ */
    /* Port management                                                      */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Opens the configuration (register read/write) serial port.
     * @param portName Platform port name (e.g. "COM3" or "/dev/ttyS0").
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT openConfigPort(const std::string &portName);

    /**
     * @brief Closes the configuration port.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT closeConfigPort();

    /**
     * @brief Opens the health monitoring (receive-only) serial port.
     * @param portName Platform port name.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT openHealthPort(const std::string &portName);

    /**
     * @brief Closes the health monitoring port.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT closeHealthPort();

    /**
     * @brief Applies framing settings to a port.
     * @param isHealthPort  true = Health port, false = Config port.
     * @param settings      Baud, data bits, parity, stop bits, flow control.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT configurePort(bool isHealthPort, const SerialPort::Config &settings);

    /* ------------------------------------------------------------------ */
    /* Board configuration                                                  */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Sets the board ID used for health frame validation.
     *
     * Must match the ID transmitted by the hardware in every health frame.
     * Typically read from settings.ini at application startup.
     *
     * @param boardId Board identifier (e.g. read from settings.ini key board_id).
     */
    void setBoardId(U16BIT boardId);

    /**
     * @brief Configures the number of ADC and DAC channels expected in each health frame.
     *
     * Must be called after loading the ConfigDatabase and before starting the
     * AcquisitionThread. Determines the variable-length health frame size.
     *
     * @param nAdc  Number of ADC channels (rows in config_adc, ordered by sequence_no).
     * @param nDac  Number of DAC channels (rows in config_dac, ordered by sequence_no).
     */
    void setChannelCounts(int nAdc, int nDac);

    /* ------------------------------------------------------------------ */
    /* Raw register access (used by MntManualTab and internally)           */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads a 16-bit hardware register.
     * @param address Register address.
     * @param data    Receives the register value.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT readRegister(U16BIT address, U16BIT &data);

    /**
     * @brief Writes a 16-bit value to a hardware register.
     * @param address Register address.
     * @param data    Value to write.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT writeRegister(U16BIT address, U16BIT data);

    /* ------------------------------------------------------------------ */
    /* ADC operations                                                       */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads the ADC observation value register.
     * @param obsRegAddr  Observation register address.
     * @param raw         Receives the raw register value.
     */
    S32BIT getAdcValue(U16BIT obsRegAddr, U16BIT &raw);

    /**
     * @brief Reads the ADC error value register.
     * @param errRegAddr  Error register address.
     * @param raw         Receives the raw register value.
     */
    S32BIT getAdcErrorValue(U16BIT errRegAddr, U16BIT &raw);

    /* ------------------------------------------------------------------ */
    /* Interlock operations                                                 */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Sets the reset bit in resetAddr to trigger an interlock reset.
     * @param resetAddr  Interlock reset register address.
     * @param bit        Reset bit position (1-indexed).
     */
    S32BIT resetInterlock(U16BIT resetAddr, U8BIT bit);

    /**
     * @brief Sets the bypass bit to enable bypass mode.
     * @param bypassAddr  Bypass register address.
     * @param bit         Bypass bit position (1-indexed).
     */
    S32BIT enableBypass(U16BIT bypassAddr, U8BIT bit);

    /**
     * @brief Clears the bypass bit to disable bypass mode.
     * @param bypassAddr  Bypass register address.
     * @param bit         Bypass bit position (1-indexed).
     */
    S32BIT disableBypass(U16BIT bypassAddr, U8BIT bit);

    /**
     * @brief Reads intlkAddr and checks whether the interlock bit is set.
     * @param intlkAddr  Interlock status register address.
     * @param bit        Interlock bit position (1-indexed).
     * @param active     Set to true if the interlock bit is 1.
     */
    S32BIT getInterlockStatus(U16BIT intlkAddr, U8BIT bit, bool &active);

    /* ------------------------------------------------------------------ */
    /* DAC operations                                                       */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Writes a new value to the DAC set-value register.
     * @param setAddr  DAC set-value register address.
     * @param value    Raw 16-bit value to write.
     */
    S32BIT updateDacValue(U16BIT setAddr, U16BIT value);

    /**
     * @brief Sets the DAC enable bit.
     * @param enAddr  DAC enable register address.
     * @param bit     Enable bit position (1-indexed).
     */
    S32BIT enableDac(U16BIT enAddr, U8BIT bit);

    /**
     * @brief Clears the DAC enable bit.
     * @param enAddr  DAC enable register address.
     * @param bit     Enable bit position (1-indexed).
     */
    S32BIT disableDac(U16BIT enAddr, U8BIT bit);

    /* ------------------------------------------------------------------ */
    /* Discrete output operations                                           */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Sets the discrete output enable bit to activate the output.
     * @param enAddr  Enable register address.
     * @param bit     Enable bit position (1-indexed).
     */
    S32BIT enableOutput(U16BIT enAddr, U8BIT bit);

    /**
     * @brief Clears the discrete output enable bit to deactivate the output.
     * @param enAddr  Enable register address.
     * @param bit     Enable bit position (1-indexed).
     */
    S32BIT disableOutput(U16BIT enAddr, U8BIT bit);

    /**
     * @brief Reads the discrete output status register and checks the status bit.
     * @param statusAddr  Status register address.
     * @param bit         Status bit position (1-indexed).
     * @param on          Set to true if the status bit is 1 (output active).
     */
    S32BIT getOutputStatus(U16BIT statusAddr, U8BIT bit, bool &on);

    /* ------------------------------------------------------------------ */
    /* Discrete input operations                                            */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads the discrete input status register and checks the status bit.
     * @param statusAddr  Status register address.
     * @param bit         Status bit position (1-indexed).
     * @param active      Set to true if the status bit is 1 (input active).
     */
    S32BIT getInputStatus(U16BIT statusAddr, U8BIT bit, bool &active);

    /* ------------------------------------------------------------------ */
    /* Health port                                                          */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Reads one 18-byte health frame from the Health port.
     * @param frame  Receives the parsed health packet payload.
     * @return ERR_SUCCESS or error code from Communication.
     */
    S32BIT readHealth(HealthPacket &frame);

    /* ------------------------------------------------------------------ */
    /* Diagnostics                                                          */
    /* ------------------------------------------------------------------ */

    /**
     * @brief Returns the last error code stored by the underlying Communication layer.
     * @return Most recent error code; ERR_SUCCESS if no error has occurred.
     */
    S32BIT getLastError() const;

private:
    /**
     * @brief Read-modify-write: sets bit @p bit (1-indexed) in register @p addr.
     */
    S32BIT setBit(U16BIT addr, U8BIT bit);

    /**
     * @brief Read-modify-write: clears bit @p bit (1-indexed) in register @p addr.
     */
    S32BIT clearBit(U16BIT addr, U8BIT bit);

    std::unique_ptr<Communication> m_comm; /**< Underlying transport layer. */
};

#endif /* DP_WRP_PRODUCTPRO_H */
