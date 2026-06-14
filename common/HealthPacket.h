/**
 * @file HealthPacket.h
 * @brief Health packet payload struct shared by Communication, ProductWrapper and UI.
 *
 * Variable-length health frame over the Health port:
 *   [0-1]              A5 A5          — header
 *   [2-3]              BoardId        — LSB first
 *   [4 .. 4+N_ADC*2-1] ADC values    — N_ADC channels, each U16BIT LSB first, 12-bit raw count
 *   [4+N_ADC*2 .. +N_DAC*2-1] DAC values — N_DAC channels, each U16BIT LSB first, 12-bit raw count
 *   [+0..+1]           Interlock Status — bitmask, bit (interlock_status_bit-1) = channel active
 *   [+2..+3]           Bypass Status    — bitmask, bit (bypass_bit-1) = channel bypassed
 *   [+4..+5]           DIn Status       — bitmask, bit (status_bit-1) = input active
 *   [+6..+7]           DOut Status      — bitmask, bit (status_bit-1) = output active
 *   [last 2]           Checksum         — 16-bit unsigned sum of all preceding bytes, LSB first
 *
 * Frame length = 14 + N_ADC*2 + N_DAC*2 bytes.
 * For N_ADC=1, N_DAC=1: 18 bytes (unchanged from single-channel configuration).
 *
 * ADC/DAC processing chain:
 *   Raw (0..0x0FFF) → Voltage = raw * 2.5 / 4095.0
 *   Voltage (x)     → Engineering Unit via eu_expression from config_adc/config_dac
 *
 * Bit positions for status bitmasks come from the ConfigDatabase:
 *   interlockStatus bit: config_adc.interlock_status_bit  (1-indexed)
 *   bypassStatus    bit: config_adc.bypass_bit            (1-indexed)
 *   discreteInStatus bit:  config_discrete_in.status_bit  (1-indexed)
 *   discreteOutStatus bit: config_discrete_out.status_bit (1-indexed)
 */

#ifndef COMMON_HEALTH_PACKET_H
#define COMMON_HEALTH_PACKET_H

#include "Types.h"

#include <QVector>
#include <QMetaType>

/**
 * @struct HealthPacket
 * @brief Parsed payload of one variable-length health frame.
 *
 * adcValues and dacValues are ordered by sequence_no from config_adc / config_dac.
 * Index 0 = first row (lowest sequence_no), matching the Parameter Display dock order.
 */
struct HealthPacket
{
    U16BIT          boardId;           /**< Board identifier received in the packet.                    */
    QVector<U16BIT> adcValues;         /**< Raw 12-bit ADC counts (0..0x0FFF), one per ADC channel.    */
    QVector<U16BIT> dacValues;         /**< Raw 12-bit DAC counts (0..0x0FFF), one per DAC channel.    */
    U16BIT          interlockStatus;   /**< Bitmask: bit (interlock_status_bit-1) = channel active.    */
    U16BIT          bypassStatus;      /**< Bitmask: bit (bypass_bit-1) = channel bypassed.            */
    U16BIT          discreteInStatus;  /**< Bitmask: bit (status_bit-1) = DI channel active.           */
    U16BIT          discreteOutStatus; /**< Bitmask: bit (status_bit-1) = DO channel active.           */
};

Q_DECLARE_METATYPE(HealthPacket)

#endif /* COMMON_HEALTH_PACKET_H */
