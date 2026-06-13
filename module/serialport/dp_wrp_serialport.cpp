/**
 * @file dp_wrp_serialport.cpp
 * @brief Serial port wrapper implementation.
 *
 * Windows: Win32 CreateFile / ReadFile / WriteFile / SetCommState.
 * Linux:   POSIX open / termios / select / read / write.
 *
 * No Qt dependency.
 */

#include "dp_wrp_serialportpro.h"

#include <cstring>
#include <string>
#include <vector>

/* ------------------------------------------------------------------ */
/* Platform includes                                                    */
/* ------------------------------------------------------------------ */

#ifdef _WIN32
#   ifndef WIN32_LEAN_AND_MEAN
#       define WIN32_LEAN_AND_MEAN
#   endif
#   include <windows.h>
#else
#   include <cerrno>
#   include <dirent.h>
#   include <fcntl.h>
#   include <sys/select.h>
#   include <sys/stat.h>
#   include <sys/types.h>
#   include <termios.h>
#   include <unistd.h>
#endif

/* ------------------------------------------------------------------ */
/* Default configuration                                               */
/* ------------------------------------------------------------------ */

const SerialPort::Config SerialPort::DEFAULT_CONFIG = {
    9600U,
    8U,
    SerialPort::Parity::None,
    SerialPort::StopBits::One,
    SerialPort::FlowControl::None
};

/* ------------------------------------------------------------------ */
/* PIMPL struct                                                         */
/* ------------------------------------------------------------------ */

struct SerialPort::Impl
{
#ifdef _WIN32
    HANDLE  m_handle;
#else
    int     m_fd;
#endif
    Config  m_config;
    U32BIT  m_readTimeoutMs;
    U32BIT  m_writeTimeoutMs;
    S32BIT  m_lastError;
    bool    m_isOpen;

    Impl()
        :
#ifdef _WIN32
          m_handle(INVALID_HANDLE_VALUE),
#else
          m_fd(-1),
#endif
          m_config(SerialPort::DEFAULT_CONFIG),
          m_readTimeoutMs(1000U),
          m_writeTimeoutMs(1000U),
          m_lastError(ERR_SUCCESS),
          m_isOpen(false)
    {}
};

/* ------------------------------------------------------------------ */
/* Platform-specific helpers                                            */
/* ------------------------------------------------------------------ */

#ifdef _WIN32

/** Ensures the port name carries the \\.\ prefix required for COM10+. */
static std::string makePortPath(const std::string &portName)
{
    if (portName.size() >= 4U && portName.substr(0U, 4U) == "\\\\.\\") {
        return portName;
    }
    return "\\\\.\\" + portName;
}

/** Applies a Config to an open Win32 handle via DCB. */
static S32BIT applyConfig(HANDLE handle, const SerialPort::Config &config)
{
    DCB dcb;
    std::memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = static_cast<DWORD>(sizeof(dcb));

    if (GetCommState(handle, &dcb) == FALSE) {
        return ERR_FAILURE;
    }

    dcb.BaudRate = static_cast<DWORD>(config.baudRate);
    dcb.ByteSize = config.dataBits;

    switch (config.parity) {
    case SerialPort::Parity::Even:
        dcb.Parity  = EVENPARITY;
        dcb.fParity = TRUE;
        break;
    case SerialPort::Parity::Odd:
        dcb.Parity  = ODDPARITY;
        dcb.fParity = TRUE;
        break;
    case SerialPort::Parity::Mark:
        dcb.Parity  = MARKPARITY;
        dcb.fParity = TRUE;
        break;
    case SerialPort::Parity::Space:
        dcb.Parity  = SPACEPARITY;
        dcb.fParity = TRUE;
        break;
    default: /* None */
        dcb.Parity  = NOPARITY;
        dcb.fParity = FALSE;
        break;
    }

    switch (config.stopBits) {
    case SerialPort::StopBits::OneAndHalf:
        dcb.StopBits = ONE5STOPBITS;
        break;
    case SerialPort::StopBits::Two:
        dcb.StopBits = TWOSTOPBITS;
        break;
    default: /* One */
        dcb.StopBits = ONESTOPBIT;
        break;
    }

    switch (config.flowControl) {
    case SerialPort::FlowControl::Hardware:
        dcb.fOutxCtsFlow = TRUE;
        dcb.fRtsControl  = RTS_CONTROL_HANDSHAKE;
        dcb.fOutX        = FALSE;
        dcb.fInX         = FALSE;
        break;
    case SerialPort::FlowControl::Software:
        dcb.fOutxCtsFlow = FALSE;
        dcb.fRtsControl  = RTS_CONTROL_DISABLE;
        dcb.fOutX        = TRUE;
        dcb.fInX         = TRUE;
        break;
    default: /* None */
        dcb.fOutxCtsFlow = FALSE;
        dcb.fRtsControl  = RTS_CONTROL_DISABLE;
        dcb.fOutX        = FALSE;
        dcb.fInX         = FALSE;
        break;
    }

    return (SetCommState(handle, &dcb) != FALSE) ? ERR_SUCCESS : ERR_FAILURE;
}

/** Applies read/write timeouts to an open Win32 handle. */
static S32BIT applyTimeouts(HANDLE handle, U32BIT readMs, U32BIT writeMs)
{
    COMMTIMEOUTS ct;
    std::memset(&ct, 0, sizeof(ct));

    if (readMs == 0U) {
        /* Return immediately with whatever is in the driver buffer. */
        ct.ReadIntervalTimeout        = MAXDWORD;
        ct.ReadTotalTimeoutMultiplier = 0U;
        ct.ReadTotalTimeoutConstant   = 0U;
    } else {
        ct.ReadIntervalTimeout        = 0U;
        ct.ReadTotalTimeoutMultiplier = 0U;
        ct.ReadTotalTimeoutConstant   = static_cast<DWORD>(readMs);
    }

    ct.WriteTotalTimeoutMultiplier = 0U;
    ct.WriteTotalTimeoutConstant   = static_cast<DWORD>(writeMs);

    return (SetCommTimeouts(handle, &ct) != FALSE) ? ERR_SUCCESS : ERR_FAILURE;
}

#else /* POSIX ------------------------------------------------------- */

/** Maps a numeric baud rate to the corresponding POSIX speed_t constant. */
static speed_t toBaudRate(U32BIT baud)
{
    switch (baud) {
    case 1200U:   return B1200;
    case 2400U:   return B2400;
    case 4800U:   return B4800;
    case 9600U:   return B9600;
    case 19200U:  return B19200;
    case 38400U:  return B38400;
    case 57600U:  return B57600;
    case 115200U: return B115200;
    case 230400U: return B230400;
    default:      return B0; /* Unsupported */
    }
}

/** Applies a Config to an open file descriptor via termios. */
static S32BIT applyConfig(int fd, const SerialPort::Config &config)
{
    const speed_t speed = toBaudRate(config.baudRate);
    if (speed == B0) {
        return ERR_INVALID_PARAM;
    }

    struct termios tty;
    std::memset(&tty, 0, sizeof(tty));
    if (tcgetattr(fd, &tty) != 0) {
        return ERR_FAILURE;
    }

    cfsetospeed(&tty, speed);
    cfsetispeed(&tty, speed);

    /* Raw mode: disable all input/output processing. */
    tty.c_iflag &= ~static_cast<tcflag_t>(IGNBRK | BRKINT | PARMRK | ISTRIP |
                                            INLCR  | IGNCR  | ICRNL  | IXON  |
                                            IXOFF  | IXANY);
    tty.c_oflag &= ~static_cast<tcflag_t>(OPOST);
    tty.c_lflag &= ~static_cast<tcflag_t>(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    tty.c_cflag |=  static_cast<tcflag_t>(CREAD | CLOCAL);

    /* Data bits */
    tty.c_cflag &= ~static_cast<tcflag_t>(CSIZE);
    switch (config.dataBits) {
    case 5U: tty.c_cflag |= CS5; break;
    case 6U: tty.c_cflag |= CS6; break;
    case 7U: tty.c_cflag |= CS7; break;
    default: tty.c_cflag |= CS8; break; /* 8 or unrecognised */
    }

    /* Parity — Mark/Space are not portable on POSIX; treated as None. */
    switch (config.parity) {
    case SerialPort::Parity::Even:
        tty.c_cflag |=  static_cast<tcflag_t>(PARENB);
        tty.c_cflag &= ~static_cast<tcflag_t>(PARODD);
        tty.c_iflag |=  static_cast<tcflag_t>(INPCK);
        break;
    case SerialPort::Parity::Odd:
        tty.c_cflag |= static_cast<tcflag_t>(PARENB | PARODD);
        tty.c_iflag |= static_cast<tcflag_t>(INPCK);
        break;
    default: /* None */
        tty.c_cflag &= ~static_cast<tcflag_t>(PARENB | PARODD);
        tty.c_iflag &= ~static_cast<tcflag_t>(INPCK);
        break;
    }

    /* Stop bits — POSIX has no 1.5; OneAndHalf falls through to One. */
    if (config.stopBits == SerialPort::StopBits::Two) {
        tty.c_cflag |=  static_cast<tcflag_t>(CSTOPB);
    } else {
        tty.c_cflag &= ~static_cast<tcflag_t>(CSTOPB);
    }

    /* Flow control */
    switch (config.flowControl) {
    case SerialPort::FlowControl::Hardware:
        tty.c_cflag |=  static_cast<tcflag_t>(CRTSCTS);
        tty.c_iflag &= ~static_cast<tcflag_t>(IXON | IXOFF | IXANY);
        break;
    case SerialPort::FlowControl::Software:
        tty.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
        tty.c_iflag |=  static_cast<tcflag_t>(IXON | IXOFF);
        break;
    default: /* None */
        tty.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
        tty.c_iflag &= ~static_cast<tcflag_t>(IXON | IXOFF | IXANY);
        break;
    }

    /* Timeouts are managed via select(); disable termios-level blocking. */
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 0;

    return (tcsetattr(fd, TCSANOW, &tty) == 0) ? ERR_SUCCESS : ERR_FAILURE;
}

/** Waits until fd is readable or timeoutMs elapses. */
static S32BIT waitReadable(int fd, U32BIT timeoutMs)
{
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);

    struct timeval tv;
    tv.tv_sec  = static_cast<time_t>(timeoutMs / 1000U);
    tv.tv_usec = static_cast<suseconds_t>((timeoutMs % 1000U) * 1000U);

    const int ret = select(fd + 1, &fds, nullptr, nullptr, &tv);
    if (ret < 0)  { return ERR_READ_FAILED; }
    if (ret == 0) { return ERR_TIMEOUT; }
    return ERR_SUCCESS;
}

/** Waits until fd is writable or timeoutMs elapses. */
static S32BIT waitWritable(int fd, U32BIT timeoutMs)
{
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);

    struct timeval tv;
    tv.tv_sec  = static_cast<time_t>(timeoutMs / 1000U);
    tv.tv_usec = static_cast<suseconds_t>((timeoutMs % 1000U) * 1000U);

    const int ret = select(fd + 1, nullptr, &fds, nullptr, &tv);
    if (ret < 0)  { return ERR_WRITE_FAILED; }
    if (ret == 0) { return ERR_TIMEOUT; }
    return ERR_SUCCESS;
}

#endif /* _WIN32 */

/* ------------------------------------------------------------------ */
/* Construction / destruction                                           */
/* ------------------------------------------------------------------ */

SerialPort::SerialPort()
    : m_impl(new Impl())
{}

SerialPort::~SerialPort()
{
    close();
}

/* ------------------------------------------------------------------ */
/* Port discovery                                                       */
/* ------------------------------------------------------------------ */

S32BIT SerialPort::getAvailablePorts(std::vector<std::string> &portList)
{
    portList.clear();

#ifdef _WIN32
    HKEY hKey;
    const LONG openResult = RegOpenKeyExA(HKEY_LOCAL_MACHINE,
                                          "HARDWARE\\DEVICEMAP\\SERIALCOMM",
                                          0U, KEY_READ, &hKey);
    if (openResult != ERROR_SUCCESS) {
        m_impl->m_lastError = ERR_FAILURE;
        return ERR_FAILURE;
    }

    CHAR  valueName[256];
    BYTE  data[256];
    DWORD index = 0U;
    LONG  result;

    do {
        DWORD valueNameSize = static_cast<DWORD>(sizeof(valueName));
        DWORD dataSize      = static_cast<DWORD>(sizeof(data));
        DWORD type          = 0U;

        result = RegEnumValueA(hKey, index, valueName, &valueNameSize,
                               nullptr, &type, data, &dataSize);
        if (result == ERROR_SUCCESS) {
            portList.push_back(std::string(reinterpret_cast<char *>(data)));
            ++index;
        }
    } while (result == ERROR_SUCCESS);

    RegCloseKey(hKey);

#else
    static const char s_sysTty[] = "/sys/class/tty";
    DIR *const dir = opendir(s_sysTty);
    if (dir == nullptr) {
        m_impl->m_lastError = ERR_FAILURE;
        return ERR_FAILURE;
    }

    const struct dirent *entry;
    while ((entry = readdir(dir)) != nullptr) {
        const std::string name(entry->d_name);
        if (name == "." || name == "..") { continue; }

        /* Only entries with a /device symlink correspond to real hardware. */
        const std::string deviceLink =
            std::string(s_sysTty) + "/" + name + "/device";
        struct stat st;
        if (stat(deviceLink.c_str(), &st) == 0) {
            portList.push_back("/dev/" + name);
        }
    }

    closedir(dir);
#endif

    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Port lifecycle                                                       */
/* ------------------------------------------------------------------ */

S32BIT SerialPort::open(const std::string &portName)
{
    if (portName.empty()) {
        m_impl->m_lastError = ERR_INVALID_PARAM;
        return ERR_INVALID_PARAM;
    }

    if (m_impl->m_isOpen) {
        m_impl->m_lastError = ERR_ALREADY_OPEN;
        return ERR_ALREADY_OPEN;
    }

#ifdef _WIN32
    const std::string path   = makePortPath(portName);
    const HANDLE      handle = CreateFileA(path.c_str(),
                                           GENERIC_READ | GENERIC_WRITE,
                                           0U, nullptr,
                                           OPEN_EXISTING,
                                           0U, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        const DWORD err     = GetLastError();
        m_impl->m_lastError = (err == ERROR_FILE_NOT_FOUND) ? ERR_PORT_NOT_FOUND
                                                             : ERR_FAILURE;
        return m_impl->m_lastError;
    }

    m_impl->m_handle = handle;

    S32BIT ret = applyConfig(m_impl->m_handle, m_impl->m_config);
    if (ret != ERR_SUCCESS) {
        CloseHandle(m_impl->m_handle);
        m_impl->m_handle    = INVALID_HANDLE_VALUE;
        m_impl->m_lastError = ret;
        return ret;
    }

    ret = applyTimeouts(m_impl->m_handle,
                        m_impl->m_readTimeoutMs,
                        m_impl->m_writeTimeoutMs);
    if (ret != ERR_SUCCESS) {
        CloseHandle(m_impl->m_handle);
        m_impl->m_handle    = INVALID_HANDLE_VALUE;
        m_impl->m_lastError = ret;
        return ret;
    }

#else
    const int fd = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        m_impl->m_lastError = (errno == ENOENT || errno == ENXIO)
                                  ? ERR_PORT_NOT_FOUND
                                  : ERR_FAILURE;
        return m_impl->m_lastError;
    }

    m_impl->m_fd = fd;

    const S32BIT ret = applyConfig(m_impl->m_fd, m_impl->m_config);
    if (ret != ERR_SUCCESS) {
        ::close(m_impl->m_fd);
        m_impl->m_fd        = -1;
        m_impl->m_lastError = ret;
        return ret;
    }
#endif

    m_impl->m_isOpen    = true;
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
}

S32BIT SerialPort::close()
{
    if (!m_impl->m_isOpen) {
        return ERR_SUCCESS;
    }

#ifdef _WIN32
    CloseHandle(m_impl->m_handle);
    m_impl->m_handle = INVALID_HANDLE_VALUE;
#else
    ::close(m_impl->m_fd);
    m_impl->m_fd = -1;
#endif

    m_impl->m_isOpen    = false;
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* I/O                                                                  */
/* ------------------------------------------------------------------ */

S32BIT SerialPort::read(U8BIT *buffer, U32BIT maxLen, U32BIT &bytesRead)
{
    bytesRead = 0U;

    if (buffer == nullptr || maxLen == 0U) {
        m_impl->m_lastError = ERR_INVALID_PARAM;
        return ERR_INVALID_PARAM;
    }

    if (!m_impl->m_isOpen) {
        m_impl->m_lastError = ERR_NOT_OPEN;
        return ERR_NOT_OPEN;
    }

#ifdef _WIN32
    DWORD n = 0U;
    if (ReadFile(m_impl->m_handle, buffer,
                 static_cast<DWORD>(maxLen), &n, nullptr) == FALSE) {
        m_impl->m_lastError = ERR_READ_FAILED;
        return ERR_READ_FAILED;
    }
    if (n == 0U) {
        /* ReadFile succeeded with 0 bytes: read timeout elapsed. */
        m_impl->m_lastError = ERR_TIMEOUT;
        return ERR_TIMEOUT;
    }
    bytesRead           = static_cast<U32BIT>(n);
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;

#else
    const S32BIT waitRet = waitReadable(m_impl->m_fd, m_impl->m_readTimeoutMs);
    if (waitRet != ERR_SUCCESS) {
        m_impl->m_lastError = waitRet;
        return waitRet;
    }

    const ssize_t n = ::read(m_impl->m_fd, buffer, static_cast<size_t>(maxLen));
    if (n < 0) {
        m_impl->m_lastError = ERR_READ_FAILED;
        return ERR_READ_FAILED;
    }

    bytesRead           = static_cast<U32BIT>(n);
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#endif
}

S32BIT SerialPort::write(const U8BIT *buffer, U32BIT len, U32BIT &bytesWritten)
{
    bytesWritten = 0U;

    if (buffer == nullptr || len == 0U) {
        m_impl->m_lastError = ERR_INVALID_PARAM;
        return ERR_INVALID_PARAM;
    }

    if (!m_impl->m_isOpen) {
        m_impl->m_lastError = ERR_NOT_OPEN;
        return ERR_NOT_OPEN;
    }

#ifdef _WIN32
    DWORD n = 0U;
    if (WriteFile(m_impl->m_handle, buffer,
                  static_cast<DWORD>(len), &n, nullptr) == FALSE) {
        bytesWritten        = static_cast<U32BIT>(n);
        m_impl->m_lastError = ERR_WRITE_FAILED;
        return ERR_WRITE_FAILED;
    }
    if (n < static_cast<DWORD>(len)) {
        bytesWritten        = static_cast<U32BIT>(n);
        m_impl->m_lastError = ERR_TIMEOUT;
        return ERR_TIMEOUT;
    }
    bytesWritten        = static_cast<U32BIT>(n);
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;

#else
    U32BIT total = 0U;
    while (total < len) {
        const S32BIT waitRet = waitWritable(m_impl->m_fd, m_impl->m_writeTimeoutMs);
        if (waitRet != ERR_SUCCESS) {
            bytesWritten        = total;
            m_impl->m_lastError = waitRet;
            return waitRet;
        }

        const ssize_t n = ::write(m_impl->m_fd,
                                   buffer + total,
                                   static_cast<size_t>(len - total));
        if (n < 0) {
            bytesWritten        = total;
            m_impl->m_lastError = ERR_WRITE_FAILED;
            return ERR_WRITE_FAILED;
        }

        total += static_cast<U32BIT>(n);
    }

    bytesWritten        = total;
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#endif
}

S32BIT SerialPort::flush()
{
    if (!m_impl->m_isOpen) {
        m_impl->m_lastError = ERR_NOT_OPEN;
        return ERR_NOT_OPEN;
    }

#ifdef _WIN32
    if (PurgeComm(m_impl->m_handle, PURGE_RXCLEAR | PURGE_TXCLEAR) == FALSE) {
        m_impl->m_lastError = ERR_FAILURE;
        return ERR_FAILURE;
    }
#else
    if (tcflush(m_impl->m_fd, TCIOFLUSH) != 0) {
        m_impl->m_lastError = ERR_FAILURE;
        return ERR_FAILURE;
    }
#endif

    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
}

/* ------------------------------------------------------------------ */
/* Configuration                                                        */
/* ------------------------------------------------------------------ */

S32BIT SerialPort::configure(const Config &config)
{
    if (config.dataBits < 5U || config.dataBits > 8U) {
        m_impl->m_lastError = ERR_INVALID_PARAM;
        return ERR_INVALID_PARAM;
    }

    m_impl->m_config = config;

    if (!m_impl->m_isOpen) {
        /* Stored; applied when open() is called. */
        return ERR_SUCCESS;
    }

#ifdef _WIN32
    const S32BIT ret = applyConfig(m_impl->m_handle, m_impl->m_config);
#else
    const S32BIT ret = applyConfig(m_impl->m_fd, m_impl->m_config);
#endif

    m_impl->m_lastError = ret;
    return ret;
}

S32BIT SerialPort::setTimeout(U32BIT readTimeoutMs, U32BIT writeTimeoutMs)
{
    m_impl->m_readTimeoutMs  = readTimeoutMs;
    m_impl->m_writeTimeoutMs = writeTimeoutMs;

    if (!m_impl->m_isOpen) {
        /* Stored; applied when open() is called. */
        return ERR_SUCCESS;
    }

#ifdef _WIN32
    const S32BIT ret    = applyTimeouts(m_impl->m_handle, readTimeoutMs, writeTimeoutMs);
    m_impl->m_lastError = ret;
    return ret;
#else
    /* POSIX: select() reads the stored values on each I/O call. */
    m_impl->m_lastError = ERR_SUCCESS;
    return ERR_SUCCESS;
#endif
}

/* ------------------------------------------------------------------ */
/* Status and diagnostics                                               */
/* ------------------------------------------------------------------ */

S32BIT SerialPort::getStatus(bool &isOpen) const
{
    isOpen = m_impl->m_isOpen;
    return ERR_SUCCESS;
}

S32BIT SerialPort::getLastError() const
{
    return m_impl->m_lastError;
}
