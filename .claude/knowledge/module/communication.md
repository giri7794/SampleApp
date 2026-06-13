# Module: Communication

## Files

| File | Location |
|------|----------|
| `dp_app_communication.h`   | `module/communication/dp_app_communication.h`   |
| `dp_app_communication.cpp` | `module/communication/dp_app_communication.cpp` |

> Note: `dp_wrp_communicationpro.h` in the same directory is incorrectly
> named and should be deleted. The correct file is `dp_app_communication.h`.

## Purpose

Project-specific hardware communication layer. Manages two serial ports
using the SerialPort wrapper and implements the hardware binary protocol
for register access and health monitoring.

## Dependencies

| Dependency | Reason |
|-----------|--------|
| `common/Types.h` | Fixed-width types |
| `common/ErrorCode.h` | Error return codes |
| `module/serialport/dp_wrp_serialportpro.h` | Serial port I/O |
| `<cstring>` | memset for sim register map initialisation |

## Class: Communication

### Nested Types

| Type | Kind | Values |
|------|------|--------|
| PortId | enum class | Config, Health |

### Public API

| Method | Returns | Description |
|--------|---------|-------------|
| `openPort(PortId, const string&)` | S32BIT | Open a port for the given role |
| `closePort(PortId)` | S32BIT | Close a port |
| `configurePort(PortId, const SerialPort::Config&)` | S32BIT | Apply serial settings |
| `setTimeout(PortId, U32BIT)` | S32BIT | Set I/O timeout (ms); applied symmetrically to read and write |
| `writeRegister(U16BIT addr, U16BIT data)` | S32BIT | Send write frame; wait for ACK |
| `readRegister(U16BIT addr, U16BIT& data)` | S32BIT | Send read frame; receive data |
| `readHealth(U8BIT& data)` | S32BIT | Read and validate one health packet |
| `getPortStatus(PortId, bool&) const` | S32BIT | Query open/closed state of a port |
| `getLastError() const` | S32BIT | Return last stored error code |

## Protocol

### Configuration Port — Write Register

```
TX: A5  ADDR_L  ADDR_H  DATA_L  DATA_H  CHK
RX: 50
```

### Configuration Port — Read Register

```
TX: A5  ADDR_L  ADDR_H  CHK
RX: 50  DATA_L  DATA_H
```

### Health Monitoring Port — Receive Packet

```
RX: A5  A5  47  75  DATA  CHK
```

### Checksum Rule

`CHK = XOR of all bytes in the frame preceding CHK`

Addresses and data values are **little-endian**.

## Simulation Mode

Enabled by defining `DP_SIMULATION` at compile time.

| Behaviour | Detail |
|-----------|--------|
| `openPort` | No-op; always ERR_SUCCESS |
| `closePort` | Delegates to SerialPort::close (safe on closed port) |
| `writeRegister` | Stores data in `m_simRegs[address & 0xFF]` |
| `readRegister` | Returns value from `m_simRegs[address & 0xFF]` |
| `readHealth` | Synthesises a valid packet with rolling `m_simHealthCounter` byte |
| `getPortStatus` | Returns `isOpen = true` always |
| Register map | 256 x U16BIT entries, zero-initialised |
| Checksum/header validation | Still executed in `readHealth` (real path shared) |

## Protocol Constants (internal, not exported)

| Constant | Value | Meaning |
|----------|-------|---------|
| FRAME_START | 0xA5 | First byte of all TX frames and health RX |
| ACK_BYTE | 0x50 | Expected first byte of all Config RX responses |
| HEALTH_BYTE1 | 0xA5 | Health frame byte 1 |
| HEALTH_BYTE2 | 0x47 | Health frame byte 2 |
| HEALTH_BYTE3 | 0x75 | Health frame byte 3 |

## Key Behaviours

- `configurePort()` and `setTimeout()` delegate to SerialPort and may be called before `openPort()`
- `readExact()` internal helper loops on partial reads until all bytes arrive or a read fails
- Not copyable; PIMPL pattern via `unique_ptr<Impl>`

## Thread Safety

Not thread-safe. External synchronisation required for concurrent access.

## Signal Flow

None. Synchronous blocking API only.
Health port is receive-only; no TX frames are sent on the health port.
