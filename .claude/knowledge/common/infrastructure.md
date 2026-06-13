# Common Infrastructure

## Files

| File | Location |
|------|----------|
| `Types.h` | `common/Types.h` |
| `ErrorCode.h` | `common/ErrorCode.h` |

## Purpose

Provides project-wide primitive type aliases and a uniform error code
scheme. Every module includes these headers. No other dependencies.

## Types.h

Include guard: `DP_COMMON_TYPES_H`  
Dependency: `<stdint.h>` (C99 / C++11)

Fixed-width integer typedefs ordered by width, signed before unsigned:

| Typedef | Underlying | Width |
|---------|-----------|-------|
| S8BIT   | int8_t    | 8-bit signed  |
| U8BIT   | uint8_t   | 8-bit unsigned |
| S16BIT  | int16_t   | 16-bit signed |
| U16BIT  | uint16_t  | 16-bit unsigned |
| S32BIT  | int32_t   | 32-bit signed |
| U32BIT  | uint32_t  | 32-bit unsigned |
| S64BIT  | int64_t   | 64-bit signed |
| U64BIT  | uint64_t  | 64-bit unsigned |

## ErrorCode.h

Include guard: `DP_COMMON_ERRORCODE_H`  
Dependency: `Types.h`

All public APIs return `S32BIT`. `ERR_SUCCESS = 0`. All failures are negative.
Constants declared as `static const S32BIT`.

| Group | Code | Value |
|-------|------|-------|
| Generic | ERR_SUCCESS | 0 |
| Generic | ERR_FAILURE | -1 |
| Parameter/State | ERR_INVALID_PARAM | -2 |
| Parameter/State | ERR_NOT_INITIALIZED | -3 |
| Parameter/State | ERR_ALREADY_OPEN | -4 |
| Parameter/State | ERR_NOT_OPEN | -5 |
| Parameter/State | ERR_NOT_SUPPORTED | -6 |
| I/O | ERR_TIMEOUT | -7 |
| I/O | ERR_READ_FAILED | -8 |
| I/O | ERR_WRITE_FAILED | -9 |
| I/O | ERR_BUFFER_OVERFLOW | -10 |
| Port | ERR_PORT_NOT_FOUND | -11 |
| Protocol | ERR_CHECKSUM | -12 |
| Protocol | ERR_INVALID_RESPONSE | -13 |

## Design Notes

- No exceptions used anywhere in the project
- `static const` used instead of `#define` for type safety
- No Qt or platform dependencies in either file
