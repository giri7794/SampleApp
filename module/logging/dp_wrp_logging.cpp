/**
 * @file dp_wrp_logging.cpp
 * @brief Application logging framework implementation.
 *
 * Thread safety:
 *   s_initialized — std::atomic<bool> for lock-free init guard.
 *   s_actionMutex — serialises writes, flush counter, and rotation for the action file.
 *   s_errorMutex  — serialises writes, flush counter, and rotation for the error file.
 *
 * Flush strategy:
 *   Files are flushed after every FLUSH_INTERVAL write calls and
 *   unconditionally on ShutdownLogging().
 *
 * Rotation strategy:
 *   When the current file reaches LOG_MAX_BYTES the file is closed and a new
 *   one is opened with an incremented three-digit suffix (_001, _002, …).
 *   The base timestamp never changes during a session.
 */

#include "dp_wrp_loggingpro.h"

#include <fstream>
#include <mutex>
#include <atomic>
#include <chrono>
#include <ctime>
#include <cstdio>
#include <cstring>
#include <string>
#include <filesystem>

/* ------------------------------------------------------------------ */
/* Internal state (translation-unit scope only)                        */
/* ------------------------------------------------------------------ */

namespace {

static constexpr int       FLUSH_INTERVAL = 10;
static constexpr long long LOG_MAX_BYTES  = 10LL * 1024LL * 1024LL;

/* Session state — written once at InitializeLogging, read at rotation. */
static std::string s_productId;
static std::string s_dailyDirStr;
static std::string s_actionBaseTime;
static std::string s_errorBaseTime;

static std::ofstream     s_actionFile;
static std::ofstream     s_errorFile;
static std::mutex        s_actionMutex;
static std::mutex        s_errorMutex;
static std::atomic<bool> s_initialized(false);
static int               s_actionCount     = 0;
static int               s_errorCount      = 0;
static int               s_actionFileIndex = 1;
static int               s_errorFileIndex  = 1;

/* ------------------------------------------------------------------ */
/* Time helpers                                                        */
/* ------------------------------------------------------------------ */

struct LocalTime
{
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int ms;
};

static LocalTime captureLocalTime()
{
    using namespace std::chrono;

    const auto now     = system_clock::now();
    const auto ms_part = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
    const std::time_t t = system_clock::to_time_t(now);

    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif

    LocalTime lt;
    lt.year   = local.tm_year + 1900;
    lt.month  = local.tm_mon  + 1;
    lt.day    = local.tm_mday;
    lt.hour   = local.tm_hour;
    lt.minute = local.tm_min;
    lt.second = local.tm_sec;
    lt.ms     = static_cast<int>(ms_part.count());
    return lt;
}

static std::string makeTimestamp(const LocalTime &lt)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d:%02d:%03d",
                  lt.hour, lt.minute, lt.second, lt.ms);
    return std::string(buf);
}

/* ------------------------------------------------------------------ */
/* File open helpers — called under the respective mutex               */
/* ------------------------------------------------------------------ */

static bool openActionFile()
{
    char idx[8];
    std::snprintf(idx, sizeof(idx), "_%03d", s_actionFileIndex);
    namespace fs = std::filesystem;
    const fs::path p = fs::path(s_dailyDirStr)
        / (s_productId + "_actions_" + s_actionBaseTime + idx + ".log");
    s_actionFile.open(p, std::ios::out | std::ios::app);
    return s_actionFile.is_open();
}

static bool openErrorFile()
{
    char idx[8];
    std::snprintf(idx, sizeof(idx), "_%03d", s_errorFileIndex);
    namespace fs = std::filesystem;
    const fs::path p = fs::path(s_dailyDirStr)
        / (s_productId + "_error_" + s_errorBaseTime + idx + ".log");
    s_errorFile.open(p, std::ios::out | std::ios::app);
    return s_errorFile.is_open();
}

} /* anonymous namespace */

/* ------------------------------------------------------------------ */
/* Public API                                                          */
/* ------------------------------------------------------------------ */

S32BIT InitializeLogging(const char *productId, const char *baseDir)
{
    if (productId == nullptr || baseDir == nullptr) {
        return ERR_INVALID_PARAM;
    }
    if (s_initialized.load(std::memory_order_acquire)) {
        return ERR_ALREADY_OPEN;
    }

    const LocalTime lt = captureLocalTime();

    char dateBuf[12];
    char timeBuf[8];
    std::snprintf(dateBuf, sizeof(dateBuf), "%04d-%02d-%02d",
                  lt.year, lt.month, lt.day);
    std::snprintf(timeBuf, sizeof(timeBuf), "%02d%02d%02d",
                  lt.hour, lt.minute, lt.second);

    namespace fs = std::filesystem;
    const fs::path dailyDir = fs::path(baseDir) / dateBuf;

    try {
        fs::create_directories(dailyDir);
    } catch (const fs::filesystem_error &) {
        return ERR_FAILURE;
    }

    s_productId       = productId;
    s_dailyDirStr     = dailyDir.string();
    s_actionBaseTime  = timeBuf;
    s_errorBaseTime   = timeBuf;
    s_actionFileIndex = 1;
    s_errorFileIndex  = 1;
    s_actionCount     = 0;
    s_errorCount      = 0;

    if (!openActionFile()) {
        return ERR_FAILURE;
    }
    if (!openErrorFile()) {
        s_actionFile.close();
        return ERR_FAILURE;
    }

    s_initialized.store(true, std::memory_order_release);
    return ERR_SUCCESS;
}

void ShutdownLogging()
{
    if (!s_initialized.load(std::memory_order_acquire)) { return; }

    s_initialized.store(false, std::memory_order_release);

    {
        const std::lock_guard<std::mutex> lock(s_actionMutex);
        if (s_actionFile.is_open()) {
            s_actionFile.flush();
            s_actionFile.close();
        }
    }
    {
        const std::lock_guard<std::mutex> lock(s_errorMutex);
        if (s_errorFile.is_open()) {
            s_errorFile.flush();
            s_errorFile.close();
        }
    }
}

void LogAction(const char *username, const char *uiModule,
               const char *action,   const char *status)
{
    if (!s_initialized.load(std::memory_order_acquire)) { return; }
    if (username == nullptr || uiModule == nullptr ||
        action   == nullptr || status   == nullptr) { return; }

    const std::string ts = makeTimestamp(captureLocalTime());

    const std::lock_guard<std::mutex> lock(s_actionMutex);

    if (s_actionFile.is_open() &&
        s_actionFile.tellp() >= static_cast<std::streampos>(LOG_MAX_BYTES))
    {
        s_actionFile.flush();
        s_actionFile.close();
        ++s_actionFileIndex;
        s_actionCount = 0;
        openActionFile(); /* best-effort; writes are lost only on open failure */
    }

    s_actionFile << ts       << ';'
                 << username << ';'
                 << uiModule << ';'
                 << action   << ';'
                 << status   << '\n';
    ++s_actionCount;
    if (s_actionCount >= FLUSH_INTERVAL) {
        s_actionFile.flush();
        s_actionCount = 0;
    }
}

void LogError(const char *module, const char *function, S32BIT returnValue)
{
    if (!s_initialized.load(std::memory_order_acquire)) { return; }
    if (module == nullptr || function == nullptr) { return; }

    const std::string ts = makeTimestamp(captureLocalTime());

    const std::lock_guard<std::mutex> lock(s_errorMutex);

    if (s_errorFile.is_open() &&
        s_errorFile.tellp() >= static_cast<std::streampos>(LOG_MAX_BYTES))
    {
        s_errorFile.flush();
        s_errorFile.close();
        ++s_errorFileIndex;
        s_errorCount = 0;
        openErrorFile();
    }

    s_errorFile << ts          << ';'
                << module      << ';'
                << function    << ';'
                << returnValue << '\n';
    ++s_errorCount;
    if (s_errorCount >= FLUSH_INTERVAL) {
        s_errorFile.flush();
        s_errorCount = 0;
    }
}
