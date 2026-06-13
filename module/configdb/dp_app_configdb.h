/**
 * @file dp_app_configdb.h
 * @brief Shared SQLite configuration database connection manager.
 *
 * All four config tables (config_adc, config_dac, config_discrete_out,
 * config_discrete_in) share one named connection.  Tabs use direct
 * QSqlQuery calls for writes; QSqlTableModel for read-only display.
 */

#ifndef DP_APP_CONFIGDB_H
#define DP_APP_CONFIGDB_H

#include "common/Types.h"
#include "common/ErrorCode.h"

#include <QString>

/**
 * @class ConfigDatabase
 * @brief Static utility for managing the named SQLite connection.
 */
class ConfigDatabase
{
public:
    /** @brief Named connection identifier used by all QSqlTableModel/QSqlQuery instances. */
    static const char * const CONNECTION_NAME;

    /**
     * @brief Opens (or replaces) the SQLite connection to filePath.
     * @return ERR_SUCCESS or ERR_FAILURE.
     */
    static S32BIT open(const QString &filePath);

    /** @brief Closes and removes the named connection. Safe to call when not open. */
    static void close();

    /**
     * @brief Runs CREATE TABLE IF NOT EXISTS for all four config tables.
     * @return ERR_SUCCESS or ERR_FAILURE.
     */
    static S32BIT createTables();

    /**
     * @brief Constructs the default .cfg file path from settings.ini.
     * @param appDirPath  Directory containing settings.ini (typically applicationDirPath).
     */
    static QString buildFilePath(const QString &appDirPath);

    /** @brief Returns true if the named connection is open. */
    static bool isOpen();

private:
    ConfigDatabase()  = delete;
    ~ConfigDatabase() = delete;
};

#endif /* DP_APP_CONFIGDB_H */
