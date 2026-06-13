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

    /** @brief Current schema version string written to config_summary. */
    static const char * const CURRENT_SCHEMA_VERSION;

    /**
     * @brief Opens (or replaces) the SQLite connection to filePath.
     * @return ERR_SUCCESS or ERR_FAILURE.
     */
    static S32BIT open(const QString &filePath);

    /** @brief Closes and removes the named connection. Safe to call when not open. */
    static void close();

    /**
     * @brief Runs CREATE TABLE IF NOT EXISTS for all five tables (including config_summary).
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

    /**
     * @brief Writes (or refreshes) the single-row config_summary table.
     *
     * Records product identity fields, current schema version, a UTC timestamp,
     * and a JSON summary of record counts for all four config tables.
     *
     * @param appDirPath  Directory containing settings.ini.
     * @return ERR_SUCCESS or ERR_FAILURE.
     */
    static S32BIT saveSummary(const QString &appDirPath);

    /**
     * @brief Compares config_summary fields against settings.ini.
     *
     * Returns ERR_SUCCESS if no row exists (new database) or all fields match.
     * Checks priority: product → version → schema.
     *
     * @param appDirPath  Directory containing settings.ini.
     * @return ERR_SUCCESS, ERR_PRODUCT_MISMATCH, ERR_VERSION_MISMATCH, or ERR_SCHEMA_MISMATCH.
     */
    static S32BIT checkCompatibility(const QString &appDirPath);

    /**
     * @brief Applies sequential SQL migration scripts from Qt resources if the
     *        stored schema version is older than CURRENT_SCHEMA_VERSION.
     *
     * For schema 1.0 databases this is a no-op.  Future migrations are applied
     * from :/dbScript/migration_X_Y_to_X_Z.sql resources in order.
     *
     * @param appDirPath  Directory containing settings.ini (unused at v1.0).
     * @return ERR_SUCCESS or ERR_FAILURE.
     */
    static S32BIT upgradeSchema(const QString &appDirPath);

    /**
     * @brief Returns the timestamp string from config_summary, or empty if unavailable.
     */
    static QString summaryTimestamp();

private:
    ConfigDatabase()  = delete;
    ~ConfigDatabase() = delete;
};

#endif /* DP_APP_CONFIGDB_H */
