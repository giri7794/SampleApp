/**
 * @file Checksum.cpp
 * @brief CRC32 checksum implementation.
 *
 * Uses the IEEE 802.3 reflected polynomial (0xEDB88320).
 * Bitwise computation — no lookup table, no global mutable state.
 */

#include "Checksum.h"

#include <cstdio>

/* ------------------------------------------------------------------ */
/* Internal helpers                                                     */
/* ------------------------------------------------------------------ */

static constexpr U32BIT CRC32_POLYNOMIAL  = 0xEDB88320U;
static constexpr U32BIT CRC32_INIT        = 0xFFFFFFFFU;
static constexpr U32BIT CRC32_FINAL_XOR   = 0xFFFFFFFFU;
static constexpr U32BIT READ_CHUNK_BYTES  = 4096U;

/**
 * Processes one byte through the CRC32 shift register.
 * Reflected (LSB-first) algorithm, polynomial 0xEDB88320.
 */
static U32BIT crc32UpdateByte(U32BIT crc, U8BIT byte)
{
    crc ^= static_cast<U32BIT>(byte);
    for (U8BIT bit = 0U; bit < 8U; ++bit) {
        if ((crc & 1U) != 0U) {
            crc = (crc >> 1U) ^ CRC32_POLYNOMIAL;
        } else {
            crc >>= 1U;
        }
    }
    return crc;
}

/* ------------------------------------------------------------------ */
/* Public API                                                           */
/* ------------------------------------------------------------------ */

S32BIT computeCRC32(const U8BIT *data, U32BIT len, U32BIT &checksum)
{
    checksum = 0U;

    if (data == nullptr) {
        return ERR_INVALID_PARAM;
    }

    U32BIT crc = CRC32_INIT;
    for (U32BIT i = 0U; i < len; ++i) {
        crc = crc32UpdateByte(crc, data[i]);
    }

    checksum = crc ^ CRC32_FINAL_XOR;
    return ERR_SUCCESS;
}

S32BIT computeFileCRC32(const char *filePath, U32BIT &checksum)
{
    checksum = 0U;

    if (filePath == nullptr) {
        return ERR_INVALID_PARAM;
    }

    std::FILE *const fp = std::fopen(filePath, "rb");
    if (fp == nullptr) {
        return ERR_FAILURE;
    }

    U8BIT   buf[READ_CHUNK_BYTES];
    U32BIT  crc = CRC32_INIT;
    std::size_t bytesRead;

    while ((bytesRead = std::fread(buf, 1U, READ_CHUNK_BYTES, fp)) > 0U) {
        for (std::size_t i = 0U; i < bytesRead; ++i) {
            crc = crc32UpdateByte(crc, buf[i]);
        }
    }

    if (std::ferror(fp) != 0) {
        std::fclose(fp);
        return ERR_READ_FAILED;
    }

    std::fclose(fp);
    checksum = crc ^ CRC32_FINAL_XOR;
    return ERR_SUCCESS;
}
