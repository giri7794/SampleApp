# Common: Checksum

## Files

| File | Location |
|------|----------|
| `Checksum.h` | `common/Checksum.h` |
| `Checksum.cpp` | `common/Checksum.cpp` |

## Purpose

CRC32 checksum utilities for memory buffers and files.
Used by the About page to display the application self-checksum.
Standard C++ only — no Qt or platform dependency.

## Dependencies

| Dependency | Reason |
|-----------|--------|
| `common/Types.h` | U8BIT, U32BIT |
| `common/ErrorCode.h` | S32BIT return codes |
| `<cstdio>` | fopen, fread, fclose, ferror |

## Public API

| Function | Signature | Description |
|----------|-----------|-------------|
| `computeCRC32` | `S32BIT computeCRC32(const U8BIT *data, U32BIT len, U32BIT &checksum)` | CRC32 of a memory buffer |
| `computeFileCRC32` | `S32BIT computeFileCRC32(const char *filePath, U32BIT &checksum)` | CRC32 of a file |

## Algorithm

- IEEE 802.3 / zlib standard
- Polynomial: 0xEDB88320 (reflected representation of 0x04C11DB7)
- Init value: 0xFFFFFFFF
- Final XOR: 0xFFFFFFFF
- Bitwise (LSB-first), no lookup table — deterministic, no global state

## Error Codes

| Condition | Code |
|-----------|------|
| Success | ERR_SUCCESS |
| Null pointer argument | ERR_INVALID_PARAM |
| File not found / cannot open | ERR_FAILURE |
| Read error during file processing | ERR_READ_FAILED |

## Usage — Application Self-Checksum (About Page)

```cpp
// In AboutPage, after QCoreApplication is initialised:
const std::string path =
    QCoreApplication::applicationFilePath().toStdString();

U32BIT crc = 0U;
const S32BIT ret = computeFileCRC32(path.c_str(), crc);
if (ret == ERR_SUCCESS) {
    // display crc formatted as 0xXXXXXXXX
}
```

## Notes

- File is read in 4096-byte chunks for efficiency
- `computeFileCRC32` opens the file in binary mode (`"rb"`)
- On Windows, filePath is expected as a local-encoding (ANSI) C string
- No global mutable state; safe to call from any point after startup
