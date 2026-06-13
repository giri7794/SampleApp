# Module: SerialPort Wrapper

## Files

| File | Location |
|------|----------|
| `dp_wrp_serialportpro.h` | `module/serialport/dp_wrp_serialportpro.h` |
| `dp_wrp_serialport.cpp`  | `module/serialport/dp_wrp_serialport.cpp`  |

## Purpose

Platform-independent serial port wrapper. One instance manages one port.
Standard C++ only — no Qt classes anywhere in the interface or implementation.

## Dependencies

| Dependency | Reason |
|-----------|--------|
| `common/Types.h` | S32BIT, U8BIT, U32BIT |
| `common/ErrorCode.h` | Error return codes |
| Win32 API (Windows) | CreateFile, ReadFile, WriteFile, SetCommState |
| POSIX termios (Linux) | open, read, write, tcsetattr, select |

## Class: SerialPort

### Nested Types

| Type | Kind | Values |
|------|------|--------|
| Parity | enum class | None, Even, Odd, Mark, Space |
| StopBits | enum class | One, OneAndHalf, Two |
| FlowControl | enum class | None, Hardware, Software |
| Config | struct | baudRate (U32BIT), dataBits (U8BIT), parity, stopBits, flowControl |

`DEFAULT_CONFIG`: 9600-8-N-1, no flow control. Defined as `static const Config`.

### Public API

| Method | Returns | Description |
|--------|---------|-------------|
| `getAvailablePorts(vector<string> &)` | S32BIT | Enumerate system serial ports |
| `open(const string &)` | S32BIT | Open port by name |
| `close()` | S32BIT | Close port; safe if already closed |
| `read(U8BIT*, U32BIT, U32BIT&)` | S32BIT | Read up to N bytes |
| `write(const U8BIT*, U32BIT, U32BIT&)` | S32BIT | Write N bytes |
| `flush()` | S32BIT | Discard RX and TX buffers |
| `configure(const Config&)` | S32BIT | Apply baud/parity/stop/flow settings |
| `setTimeout(U32BIT, U32BIT)` | S32BIT | Set read and write timeouts (ms) |
| `getStatus(bool&) const` | S32BIT | Query open/closed state |
| `getLastError() const` | S32BIT | Return last stored error code |

### Key Behaviours

- `configure()` and `setTimeout()` may be called before `open()`; settings are stored and applied at open time
- `timeout = 0`: non-blocking (return immediately with available data)
- Not copyable; move not provided
- PIMPL pattern: `struct Impl` defined in `.cpp`, owned by `unique_ptr<Impl>`

### Platform Details

| Concern | Windows | Linux |
|---------|---------|-------|
| Port path | `\\.\COMn` prefixed automatically | Full path as given |
| Port enumeration | Registry `HARDWARE\DEVICEMAP\SERIALCOMM` | `/sys/class/tty/*/device` symlink |
| Timeouts | COMMTIMEOUTS via SetCommTimeouts | `select()` before each read/write |
| Mark/Space parity | Supported via DCB | Falls back to None (not portable) |
| 1.5 stop bits | ONE5STOPBITS | Falls back to One |

### Error Code Mapping

| Condition | Code |
|-----------|------|
| Success | ERR_SUCCESS |
| Null buffer / zero length | ERR_INVALID_PARAM |
| Already open | ERR_ALREADY_OPEN |
| Not open | ERR_NOT_OPEN |
| Port not found | ERR_PORT_NOT_FOUND |
| OS read failure | ERR_READ_FAILED |
| OS write failure | ERR_WRITE_FAILED |
| Timeout elapsed | ERR_TIMEOUT |

## Thread Safety

Not thread-safe. External synchronisation required for concurrent access.

## Signal Flow

None. Synchronous blocking API only.
