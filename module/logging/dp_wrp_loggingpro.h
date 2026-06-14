/**
 * @file dp_wrp_loggingpro.h
 * @brief Application logging framework — action log and error log.
 *
 * Pure C++17.  No Qt dependencies.  Thread-safe.  Single global instance.
 *
 * Usage:
 *   1. Call InitializeLogging() once at application startup.
 *   2. Call LogAction() / LogError() from any thread.
 *   3. Call ShutdownLogging() once at application shutdown.
 *
 * Log files are created under:
 *   <baseDir>/<yyyy-MM-dd>/<productId>_actions_<hhmmss>_001.log
 *   <baseDir>/<yyyy-MM-dd>/<productId>_error_<hhmmss>_001.log
 *
 * When a file reaches 10 MB a new file is opened automatically:
 *   <productId>_actions_<hhmmss>_002.log, _003.log, …
 *
 * Records are flushed every FLUSH_INTERVAL writes and on ShutdownLogging().
 */

#ifndef DP_WRP_LOGGINGPRO_H
#define DP_WRP_LOGGINGPRO_H

#include "common/Types.h"
#include "common/ErrorCode.h"

/**
 * @brief Opens the daily log directory and both log files.
 *
 * Creates the directory tree <baseDir>/<yyyy-MM-dd>/ if not present.
 * Opens two UTF-8 log files in append mode.  Safe to call only once;
 * subsequent calls return ERR_ALREADY_OPEN without re-initialising.
 *
 * @param productId  Product identifier written into the filename
 *                   (e.g., "DP-APP-1234").  Must not be nullptr.
 * @param baseDir    Root reports directory.  May be absolute or relative
 *                   to the process working directory.  Must not be nullptr.
 * @return ERR_SUCCESS, ERR_INVALID_PARAM, ERR_ALREADY_OPEN, or ERR_FAILURE.
 */
S32BIT InitializeLogging(const char *productId, const char *baseDir);

/**
 * @brief Flushes and closes both log files.
 *
 * Safe to call if InitializeLogging() was never called or already returned
 * ERR_FAILURE.  After this call LogAction() and LogError() are no-ops.
 */
void ShutdownLogging();

/**
 * @brief Appends one record to the action log.
 *
 * Format: hh:mm:ss:zzz;<username>;<uiModule>;<action>;<status>
 *
 * No-op if the framework has not been initialised.  No-op if any
 * pointer argument is nullptr.
 *
 * @param username   Authenticated username (e.g., "admin").
 * @param uiModule   UI module where the action originated
 *                   (e.g., "Authentication", "Administrator").
 * @param action     Human-readable action description
 *                   (e.g., "Login", "Save Configuration").
 * @param status     Outcome — "SUCCESS" or "FAILURE".
 */
void LogAction(const char *username, const char *uiModule,
               const char *action,   const char *status);

/**
 * @brief Appends one record to the error log.
 *
 * Format: hh:mm:ss:zzz;<module>;<function>;<returnValue>
 *
 * No-op if the framework has not been initialised.  No-op if any
 * pointer argument is nullptr.
 *
 * @param module       Module name where the error occurred
 *                     (e.g., "Database", "SerialPort").
 * @param function     Function name that returned the error code.
 * @param returnValue  Numeric error code (e.g., ERR_FAILURE = -1).
 */
void LogError(const char *module, const char *function, S32BIT returnValue);

#endif /* DP_WRP_LOGGINGPRO_H */
