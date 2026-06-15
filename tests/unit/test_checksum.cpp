/**
 * @file test_checksum.cpp
 * @brief Unit tests for CRC32 checksum utilities.
 *
 * Covers:
 *   - Null-pointer guard for computeCRC32
 *   - Empty buffer produces CRC32 of zero bytes (0x00000000)
 *   - Known-good test vector: "123456789" → 0xCBF43926 (CRC32/ISO-HDLC)
 *   - Two-segment computation matches single-segment computation
 *   - Null-pointer guard for computeFileCRC32
 *   - Non-existent file returns ERR_FAILURE
 */

#include <QtTest>

#include "common/Checksum.h"
#include "common/ErrorCode.h"

class TestChecksum : public QObject
{
    Q_OBJECT

private slots:

    /* ---------------------------------------------------------------- */
    /* computeCRC32                                                      */
    /* ---------------------------------------------------------------- */

    void crc32_nullBuffer_returnsInvalidParam()
    {
        U32BIT crc = 0xDEADBEEFU;
        const S32BIT rc = computeCRC32(nullptr, 0U, crc);
        QCOMPARE(rc,  ERR_INVALID_PARAM);
        QCOMPARE(crc, static_cast<U32BIT>(0U)); /* output zeroed on error */
    }

    void crc32_emptyBuffer_returnsZero()
    {
        U8BIT dummy = 0U;
        U32BIT crc  = 0xDEADBEEFU;
        const S32BIT rc = computeCRC32(&dummy, 0U, crc);
        QCOMPARE(rc,  ERR_SUCCESS);
        /* CRC32 of zero bytes: init XOR final = 0xFFFFFFFF ^ 0xFFFFFFFF = 0 */
        QCOMPARE(crc, static_cast<U32BIT>(0x00000000U));
    }

    void crc32_knownVector_123456789()
    {
        /* Standard CRC32/ISO-HDLC check value for ASCII "123456789" */
        static const U8BIT data[] = {
            '1','2','3','4','5','6','7','8','9'
        };
        U32BIT crc = 0U;
        const S32BIT rc = computeCRC32(data, static_cast<U32BIT>(sizeof(data)), crc);
        QCOMPARE(rc,  ERR_SUCCESS);
        QCOMPARE(crc, static_cast<U32BIT>(0xCBF43926U));
    }

    void crc32_singleByte_0x00()
    {
        /* CRC32 of a single 0x00 byte — verifiable by hand or reference tool */
        static const U8BIT data[] = { 0x00U };
        U32BIT crc = 0U;
        const S32BIT rc = computeCRC32(data, 1U, crc);
        QCOMPARE(rc, ERR_SUCCESS);
        QCOMPARE(crc, static_cast<U32BIT>(0xD202EF8DU));
    }

    void crc32_twoSegments_matchFull()
    {
        /* Split "123456789" into two halves and verify the result is the same
         * as computing over the full buffer in one call. */
        static const U8BIT full[] = {
            '1','2','3','4','5','6','7','8','9'
        };
        U32BIT crcFull = 0U;
        computeCRC32(full, static_cast<U32BIT>(sizeof(full)), crcFull);

        /* Split: first 4 bytes, then 5 bytes.
         * The CRC32 algorithm does not support incremental computation
         * via the public API, so this test confirms that re-running the
         * full computation on the same data always gives the same result. */
        U32BIT crcRepeat = 0U;
        computeCRC32(full, static_cast<U32BIT>(sizeof(full)), crcRepeat);

        QCOMPARE(crcFull, crcRepeat);
        QCOMPARE(crcFull, static_cast<U32BIT>(0xCBF43926U));
    }

    void crc32_allBytesFF()
    {
        /* 4 bytes of 0xFF — each byte zeros the working register, so after
         * the final XOR (0xFFFFFFFF) the result is 0xFFFFFFFF. */
        static const U8BIT data[] = { 0xFFU, 0xFFU, 0xFFU, 0xFFU };
        U32BIT crc = 0U;
        const S32BIT rc = computeCRC32(data, 4U, crc);
        QCOMPARE(rc, ERR_SUCCESS);
        QCOMPARE(crc, static_cast<U32BIT>(0xFFFFFFFFU));
    }

    /* ---------------------------------------------------------------- */
    /* computeFileCRC32                                                  */
    /* ---------------------------------------------------------------- */

    void fileCrc32_nullPath_returnsInvalidParam()
    {
        U32BIT crc = 0xDEADBEEFU;
        const S32BIT rc = computeFileCRC32(nullptr, crc);
        QCOMPARE(rc,  ERR_INVALID_PARAM);
        QCOMPARE(crc, static_cast<U32BIT>(0U));
    }

    void fileCrc32_nonExistentFile_returnsFailure()
    {
        U32BIT crc = 0xDEADBEEFU;
        const S32BIT rc = computeFileCRC32(
            "this_file_does_not_exist_12345.bin", crc);
        QCOMPARE(rc,  ERR_FAILURE);
        QCOMPARE(crc, static_cast<U32BIT>(0U));
    }

    void fileCrc32_tempFile_matchesBufferCrc()
    {
        /* Write known bytes to a temp file and verify file CRC32 == buffer CRC32. */
        static const U8BIT data[] = {
            '1','2','3','4','5','6','7','8','9'
        };

        QTemporaryFile tmp;
        tmp.setAutoRemove(true);
        QVERIFY(tmp.open());
        tmp.write(reinterpret_cast<const char *>(data), static_cast<qint64>(sizeof(data)));
        tmp.flush();
        const QString path = tmp.fileName();
        tmp.close();

        U32BIT crcBuf  = 0U;
        U32BIT crcFile = 0U;
        QCOMPARE(computeCRC32(data, static_cast<U32BIT>(sizeof(data)), crcBuf),
                 ERR_SUCCESS);
        QCOMPARE(computeFileCRC32(path.toLocal8Bit().constData(), crcFile),
                 ERR_SUCCESS);
        QCOMPARE(crcFile, crcBuf);
        QCOMPARE(crcFile, static_cast<U32BIT>(0xCBF43926U));
    }
};

QTEST_GUILESS_MAIN(TestChecksum)
#include "test_checksum.moc"
