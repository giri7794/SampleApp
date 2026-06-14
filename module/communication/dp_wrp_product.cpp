/**
 * @file dp_wrp_product.cpp
 * @brief Product Wrapper implementation.
 */

#include "dp_wrp_productpro.h"
#include "dp_app_communication.h"

/* ------------------------------------------------------------------ */
/* Construction / destruction                                          */
/* ------------------------------------------------------------------ */

ProductWrapper::ProductWrapper()
    : m_comm(std::make_unique<Communication>())
{
}

ProductWrapper::~ProductWrapper()
{
    /* Communication destructor closes ports automatically. */
}

/* ------------------------------------------------------------------ */
/* Port management                                                     */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::openConfigPort(const std::string &portName)
{
    return m_comm->openPort(Communication::PortId::Config, portName);
}

S32BIT ProductWrapper::closeConfigPort()
{
    return m_comm->closePort(Communication::PortId::Config);
}

S32BIT ProductWrapper::openHealthPort(const std::string &portName)
{
    return m_comm->openPort(Communication::PortId::Health, portName);
}

S32BIT ProductWrapper::closeHealthPort()
{
    return m_comm->closePort(Communication::PortId::Health);
}

S32BIT ProductWrapper::configurePort(bool isHealthPort,
                                     const SerialPort::Config &settings)
{
    const Communication::PortId id = isHealthPort
                                     ? Communication::PortId::Health
                                     : Communication::PortId::Config;
    return m_comm->configurePort(id, settings);
}

/* ------------------------------------------------------------------ */
/* Raw register access                                                 */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::readRegister(U16BIT address, U16BIT &data)
{
    return m_comm->readRegister(address, data);
}

S32BIT ProductWrapper::writeRegister(U16BIT address, U16BIT data)
{
    return m_comm->writeRegister(address, data);
}

/* ------------------------------------------------------------------ */
/* ADC operations                                                      */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::getAdcValue(U16BIT obsRegAddr, U16BIT &raw)
{
    return m_comm->readRegister(obsRegAddr, raw);
}

S32BIT ProductWrapper::getAdcErrorValue(U16BIT errRegAddr, U16BIT &raw)
{
    return m_comm->readRegister(errRegAddr, raw);
}

/* ------------------------------------------------------------------ */
/* Interlock operations                                                */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::resetInterlock(U16BIT resetAddr, U8BIT bit)
{
    return setBit(resetAddr, bit);
}

S32BIT ProductWrapper::enableBypass(U16BIT bypassAddr, U8BIT bit)
{
    return setBit(bypassAddr, bit);
}

S32BIT ProductWrapper::disableBypass(U16BIT bypassAddr, U8BIT bit)
{
    return clearBit(bypassAddr, bit);
}

S32BIT ProductWrapper::getInterlockStatus(U16BIT intlkAddr, U8BIT bit, bool &active)
{
    if (bit == 0U || bit > 16U) { return ERR_INVALID_PARAM; }
    U16BIT val = 0U;
    const S32BIT rc = m_comm->readRegister(intlkAddr, val);
    if (rc != ERR_SUCCESS) { return rc; }
    active = ((val & static_cast<U16BIT>(1U << (static_cast<unsigned>(bit) - 1U))) != 0U);
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* DAC operations                                                      */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::updateDacValue(U16BIT setAddr, U16BIT value)
{
    return m_comm->writeRegister(setAddr, value);
}

S32BIT ProductWrapper::enableDac(U16BIT enAddr, U8BIT bit)
{
    return setBit(enAddr, bit);
}

S32BIT ProductWrapper::disableDac(U16BIT enAddr, U8BIT bit)
{
    return clearBit(enAddr, bit);
}

/* ------------------------------------------------------------------ */
/* Discrete output operations                                          */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::enableOutput(U16BIT enAddr, U8BIT bit)
{
    return setBit(enAddr, bit);
}

S32BIT ProductWrapper::disableOutput(U16BIT enAddr, U8BIT bit)
{
    return clearBit(enAddr, bit);
}

S32BIT ProductWrapper::getOutputStatus(U16BIT statusAddr, U8BIT bit, bool &on)
{
    if (bit == 0U || bit > 16U) { return ERR_INVALID_PARAM; }
    U16BIT val = 0U;
    const S32BIT rc = m_comm->readRegister(statusAddr, val);
    if (rc != ERR_SUCCESS) { return rc; }
    on = ((val & static_cast<U16BIT>(1U << (static_cast<unsigned>(bit) - 1U))) != 0U);
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Discrete input operations                                           */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::getInputStatus(U16BIT statusAddr, U8BIT bit, bool &active)
{
    if (bit == 0U || bit > 16U) { return ERR_INVALID_PARAM; }
    U16BIT val = 0U;
    const S32BIT rc = m_comm->readRegister(statusAddr, val);
    if (rc != ERR_SUCCESS) { return rc; }
    active = ((val & static_cast<U16BIT>(1U << (static_cast<unsigned>(bit) - 1U))) != 0U);
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Board configuration                                                 */
/* ------------------------------------------------------------------ */

void ProductWrapper::setBoardId(U16BIT boardId)
{
    m_comm->setBoardId(boardId);
}

void ProductWrapper::setChannelCounts(int nAdc, int nDac)
{
    m_comm->setChannelCounts(nAdc, nDac);
}

/* ------------------------------------------------------------------ */
/* Health port                                                         */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::readHealth(HealthPacket &frame)
{
    return m_comm->readHealth(frame);
}

/* ------------------------------------------------------------------ */
/* Diagnostics                                                         */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::getLastError() const
{
    return m_comm->getLastError();
}

/* ------------------------------------------------------------------ */
/* Private helpers                                                     */
/* ------------------------------------------------------------------ */

S32BIT ProductWrapper::setBit(U16BIT addr, U8BIT bit)
{
    if (bit == 0U || bit > 16U) { return ERR_INVALID_PARAM; }
    U16BIT val = 0U;
    const S32BIT rc = m_comm->readRegister(addr, val);
    if (rc != ERR_SUCCESS) { return rc; }
    val = static_cast<U16BIT>(
        val | static_cast<U16BIT>(1U << (static_cast<unsigned>(bit) - 1U)));
    return m_comm->writeRegister(addr, val);
}

S32BIT ProductWrapper::clearBit(U16BIT addr, U8BIT bit)
{
    if (bit == 0U || bit > 16U) { return ERR_INVALID_PARAM; }
    U16BIT val = 0U;
    const S32BIT rc = m_comm->readRegister(addr, val);
    if (rc != ERR_SUCCESS) { return rc; }
    val = static_cast<U16BIT>(
        val & ~static_cast<U16BIT>(1U << (static_cast<unsigned>(bit) - 1U)));
    return m_comm->writeRegister(addr, val);
}
