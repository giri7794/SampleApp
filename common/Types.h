/**
 * @file Types.h
 * @brief Platform-independent fixed-width integer type definitions.
 *
 * Provides a consistent set of sized integer typedefs for use across
 * all modules. Relies on <stdint.h> (C99/C++11) to guarantee width
 * on both Windows and Linux.
 */

#ifndef DP_COMMON_TYPES_H
#define DP_COMMON_TYPES_H

#include <stdint.h>

/** @defgroup Types Fixed-Width Integer Types
 *  @{
 */

/** Signed 8-bit integer. Range: -128 to 127. */
typedef int8_t   S8BIT;

/** Unsigned 8-bit integer. Range: 0 to 255. */
typedef uint8_t  U8BIT;

/** Signed 16-bit integer. Range: -32768 to 32767. */
typedef int16_t  S16BIT;

/** Unsigned 16-bit integer. Range: 0 to 65535. */
typedef uint16_t U16BIT;

/** Signed 32-bit integer. Range: -2147483648 to 2147483647. */
typedef int32_t  S32BIT;

/** Unsigned 32-bit integer. Range: 0 to 4294967295. */
typedef uint32_t U32BIT;

/** Signed 64-bit integer. */
typedef int64_t  S64BIT;

/** Unsigned 64-bit integer. */
typedef uint64_t U64BIT;

/** @} */

#endif /* DP_COMMON_TYPES_H */
