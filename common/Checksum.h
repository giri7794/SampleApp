/**
 * @file Checksum.h
 * @brief CRC32 checksum utilities.
 *
 * Provides CRC32 computation for memory buffers and files.
 * Uses the IEEE 802.3 polynomial (0xEDB88320, reflected).
 *
 * All APIs return S32BIT. ERR_SUCCESS (0) indicates success.
 * No exceptions are thrown.
 */

#ifndef DP_COMMON_CHECKSUM_H
#define DP_COMMON_CHECKSUM_H

#include "Types.h"
#include "ErrorCode.h"

/** @defgroup Checksum CRC32 Checksum Utilities
 *  @{
 */

/**
 * @brief Computes the CRC32 checksum of a memory buffer.
 *
 * Uses the IEEE 802.3 polynomial (0xEDB88320).
 *
 * @param[in]  data     Pointer to the input buffer.
 * @param[in]  len      Number of bytes to process.
 * @param[out] checksum Receives the computed CRC32 value.
 * @return ERR_SUCCESS       – checksum computed successfully.
 * @return ERR_INVALID_PARAM – data is nullptr.
 */
S32BIT computeCRC32(const U8BIT *data, U32BIT len, U32BIT &checksum);

/**
 * @brief Computes the CRC32 checksum of a file.
 *
 * Opens the file in binary mode, reads it in chunks, and computes
 * the CRC32 over the entire content. Intended for computing the
 * application self-checksum at startup.
 *
 * @param[in]  filePath Null-terminated path to the file.
 * @param[out] checksum Receives the computed CRC32 value.
 * @return ERR_SUCCESS       – checksum computed successfully.
 * @return ERR_INVALID_PARAM – filePath is nullptr.
 * @return ERR_FAILURE       – file could not be opened.
 * @return ERR_READ_FAILED   – a read error occurred during processing.
 */
S32BIT computeFileCRC32(const char *filePath, U32BIT &checksum);

/** @} */

#endif /* DP_COMMON_CHECKSUM_H */
