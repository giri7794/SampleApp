/**
 * @file dp_app_configdb.cpp
 * @brief Configuration database connection manager implementation.
 */

#include "dp_app_configdb.h"
#include "module/logging/dp_wrp_loggingpro.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSettings>
#include <QDateTime>
#include <QFile>

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */

const char * const ConfigDatabase::CONNECTION_NAME      = "dp_cfg_db";
const char * const ConfigDatabase::CURRENT_SCHEMA_VERSION = "2.0";

static const char * const CREATE_STMTS[] = {

    "CREATE TABLE IF NOT EXISTS config_adc ("
    "  parameter_id             INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no              INTEGER     NOT NULL DEFAULT 1,"
    "  parameter_name           VARCHAR(20) NOT NULL DEFAULT '',"
    "  unit                     VARCHAR(10) NOT NULL DEFAULT '',"
    "  minimum                  DOUBLE      NOT NULL DEFAULT 0.0,"
    "  maximum                  DOUBLE      NOT NULL DEFAULT 0.0,"
    "  eu_expression            VARCHAR(20) NOT NULL DEFAULT 'x',"
    "  obs_value_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  err_value_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  interlock_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  interlock_status_bit     INTEGER     NOT NULL DEFAULT 1,"
    "  bypass_reg_addr          VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  bypass_bit               INTEGER     NOT NULL DEFAULT 1,"
    "  interlock_reset_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  reset_bit                INTEGER     NOT NULL DEFAULT 1,"
    "  min_threshold_reg_addr   VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  max_threshold_reg_addr   VARCHAR(4)  NOT NULL DEFAULT '0000'"
    ")",

    "CREATE TABLE IF NOT EXISTS config_dac ("
    "  parameter_id         INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no          INTEGER     NOT NULL DEFAULT 1,"
    "  parameter_name       VARCHAR(20) NOT NULL DEFAULT '',"
    "  unit                 VARCHAR(10) NOT NULL DEFAULT '',"
    "  minimum              DOUBLE      NOT NULL DEFAULT 0.0,"
    "  maximum              DOUBLE      NOT NULL DEFAULT 0.0,"
    "  eu_expression        VARCHAR(20) NOT NULL DEFAULT 'x',"
    "  set_value_reg_addr   VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  dac_enable_reg_addr  VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  dac_enable_bit       INTEGER     NOT NULL DEFAULT 1"
    ")",

    "CREATE TABLE IF NOT EXISTS config_discrete_out ("
    "  parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no     INTEGER     NOT NULL DEFAULT 1,"
    "  parameter_name  VARCHAR(20) NOT NULL DEFAULT '',"
    "  enable_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  enable_bit      INTEGER     NOT NULL DEFAULT 1,"
    "  status_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  status_bit      INTEGER     NOT NULL DEFAULT 1"
    ")",

    "CREATE TABLE IF NOT EXISTS config_discrete_in ("
    "  parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no     INTEGER     NOT NULL DEFAULT 1,"
    "  parameter_name  VARCHAR(20) NOT NULL DEFAULT '',"
    "  status_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  status_bit      INTEGER     NOT NULL DEFAULT 1"
    ")",

    "CREATE TABLE IF NOT EXISTS config_summary ("
    "  product_id        TEXT NOT NULL DEFAULT '',"
    "  prod_type_id      TEXT NOT NULL DEFAULT '',"
    "  app_maj_ver       TEXT NOT NULL DEFAULT '',"
    "  app_min_ver       TEXT NOT NULL DEFAULT '',"
    "  db_schema_version TEXT NOT NULL DEFAULT '',"
    "  timestamp         TEXT NOT NULL DEFAULT '',"
    "  summary_json      TEXT NOT NULL DEFAULT ''"
    ")",

    "CREATE TABLE IF NOT EXISTS config_interlock_limits ("
    "  parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  parameter_name  VARCHAR(20) NOT NULL DEFAULT '',"
    "  user_min        DOUBLE      NOT NULL DEFAULT 0.0,"
    "  user_max        DOUBLE      NOT NULL DEFAULT 0.0,"
    "  last_updated    TEXT        NOT NULL DEFAULT ''"
    ")",

    "CREATE TABLE IF NOT EXISTS config_dac_runtime ("
    "  parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  parameter_name  VARCHAR(20) NOT NULL DEFAULT '',"
    "  user_value      DOUBLE      NOT NULL DEFAULT 0.0,"
    "  last_updated    TEXT        NOT NULL DEFAULT ''"
    ")"
};

static constexpr int CREATE_STMT_COUNT =
    static_cast<int>(sizeof(CREATE_STMTS) / sizeof(CREATE_STMTS[0]));

/* ------------------------------------------------------------------ */
/* ConfigDatabase — connection lifecycle                               */
/* ------------------------------------------------------------------ */

S32BIT ConfigDatabase::open(const QString &filePath)
{
    QSqlDatabase db = QSqlDatabase::addDatabase(
        QLatin1String("QSQLITE"), QLatin1String(CONNECTION_NAME));
    db.setDatabaseName(filePath);
    if (!db.open()) {
        LogError("Database", "ConfigDatabase::open", ERR_FAILURE);
        return ERR_FAILURE;
    }
    return ERR_SUCCESS;
}

void ConfigDatabase::close()
{
    /* Inner scope ensures the QSqlDatabase copy is destroyed before
     * removeDatabase(), which Qt requires. */
    {
        QSqlDatabase db =
            QSqlDatabase::database(QLatin1String(CONNECTION_NAME), false);
        if (db.isOpen()) {
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(QLatin1String(CONNECTION_NAME));
}

S32BIT ConfigDatabase::createTables()
{
    QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(CONNECTION_NAME));
    if (!db.isOpen()) {
        return ERR_FAILURE;
    }

    QSqlQuery q(db);
    for (int i = 0; i < CREATE_STMT_COUNT; ++i) {
        if (!q.exec(QLatin1String(CREATE_STMTS[i]))) {
            LogError("Database", "ConfigDatabase::createTables", ERR_FAILURE);
            return ERR_FAILURE;
        }
    }
    return ERR_SUCCESS;
}

QString ConfigDatabase::buildFilePath(const QString &appDirPath)
{
    QSettings cfg(appDirPath + QLatin1String("/settings.ini"),
                  QSettings::IniFormat);

    const QString productId  = cfg.value(QLatin1String("product_id"),
                                         QLatin1String("PRODUCT")).toString();
    const QString prodTypeId = cfg.value(QLatin1String("prod_type_id"),
                                         QLatin1String("00")).toString();
    const QString appMajVer  = cfg.value(QLatin1String("app_maj_ver"),
                                         QLatin1String("0")).toString();
    const QString appMinVer  = cfg.value(QLatin1String("app_min_ver"),
                                         QLatin1String("00")).toString();

    return appDirPath
           + QLatin1String("/")  + productId
           + QLatin1String("_") + prodTypeId
           + QLatin1String("_") + appMajVer
           + QLatin1String("_") + appMinVer
           + QLatin1String(".cfg");
}

bool ConfigDatabase::isOpen()
{
    const QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(CONNECTION_NAME), false);
    return db.isOpen();
}

/* ------------------------------------------------------------------ */
/* ConfigDatabase — schema version management                          */
/* ------------------------------------------------------------------ */

S32BIT ConfigDatabase::saveSummary(const QString &appDirPath)
{
    QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(CONNECTION_NAME));
    if (!db.isOpen()) { return ERR_FAILURE; }

    /* Read identity fields from settings.ini. */
    QSettings cfg(appDirPath + QLatin1String("/settings.ini"),
                  QSettings::IniFormat);
    const QString productId  = cfg.value(QLatin1String("product_id"),
                                         QLatin1String("")).toString();
    const QString prodTypeId = cfg.value(QLatin1String("prod_type_id"),
                                         QLatin1String("")).toString();
    const QString appMajVer  = cfg.value(QLatin1String("app_maj_ver"),
                                         QLatin1String("")).toString();
    const QString appMinVer  = cfg.value(QLatin1String("app_min_ver"),
                                         QLatin1String("")).toString();

    /* Always use the compiled-in schema version, not the value from settings.ini. */
    const QString schemaVer  = QLatin1String(CURRENT_SCHEMA_VERSION);

    /* Count rows in each config table. */
    QSqlQuery q(db);

    auto countRows = [&](const char *table) -> int {
        const QString sql = QString(QLatin1String("SELECT COUNT(*) FROM %1")).arg(
            QLatin1String(table));
        if (q.exec(sql) && q.next()) { return q.value(0).toInt(); }
        return 0;
    };

    const int adcCount   = countRows("config_adc");
    const int dacCount   = countRows("config_dac");
    const int doCount    = countRows("config_discrete_out");
    const int diCount    = countRows("config_discrete_in");
    const int ilCount    = countRows("config_interlock_limits");
    const int drtCount   = countRows("config_dac_runtime");

    /* Build summary JSON string. */
    const QString json = QString(
        QLatin1String("{\"schema_version\":\"%1\","
                      "\"config_adc\":%2,"
                      "\"config_dac\":%3,"
                      "\"config_discrete_out\":%4,"
                      "\"config_discrete_in\":%5,"
                      "\"config_interlock_limits\":%6,"
                      "\"config_dac_runtime\":%7}"))
        .arg(schemaVer)
        .arg(adcCount)
        .arg(dacCount)
        .arg(doCount)
        .arg(diCount)
        .arg(ilCount)
        .arg(drtCount);

    const QString ts = QDateTime::currentDateTime().toString(
        QLatin1String("yyyy-MM-dd HH:mm:ss"));

    /* Single-row: always DELETE then INSERT. */
    if (!q.exec(QLatin1String("DELETE FROM config_summary"))) {
        LogError("Database", "ConfigDatabase::saveSummary", ERR_FAILURE);
        return ERR_FAILURE;
    }

    q.prepare(QLatin1String(
        "INSERT INTO config_summary "
        "(product_id,prod_type_id,app_maj_ver,app_min_ver,"
        " db_schema_version,timestamp,summary_json) "
        "VALUES (?,?,?,?,?,?,?)"));
    q.addBindValue(productId);
    q.addBindValue(prodTypeId);
    q.addBindValue(appMajVer);
    q.addBindValue(appMinVer);
    q.addBindValue(schemaVer);
    q.addBindValue(ts);
    q.addBindValue(json);

    if (!q.exec()) {
        LogError("Database", "ConfigDatabase::saveSummary", ERR_FAILURE);
        return ERR_FAILURE;
    }

    return ERR_SUCCESS;
}

S32BIT ConfigDatabase::checkCompatibility(const QString &appDirPath)
{
    const QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(CONNECTION_NAME), false);
    if (!db.isOpen()) { return ERR_FAILURE; }

    QSqlQuery q(db);
    const bool hasRow = q.exec(QLatin1String(
        "SELECT product_id,prod_type_id,app_maj_ver,app_min_ver,db_schema_version "
        "FROM config_summary LIMIT 1")) && q.next();

    if (!hasRow) {
        /* New database — no row to compare against. */
        return ERR_SUCCESS;
    }

    const QString dbProductId  = q.value(0).toString();
    const QString dbProdTypeId = q.value(1).toString();
    const QString dbAppMajVer  = q.value(2).toString();
    const QString dbAppMinVer  = q.value(3).toString();
    const QString dbSchemaVer  = q.value(4).toString();

    QSettings cfg(appDirPath + QLatin1String("/settings.ini"),
                  QSettings::IniFormat);

    /* Priority: product → version → schema. */
    if (dbProductId  != cfg.value(QLatin1String("product_id"),   QLatin1String("")).toString() ||
        dbProdTypeId != cfg.value(QLatin1String("prod_type_id"), QLatin1String("")).toString()) {
        return ERR_PRODUCT_MISMATCH;
    }

    if (dbAppMajVer != cfg.value(QLatin1String("app_maj_ver"), QLatin1String("")).toString() ||
        dbAppMinVer != cfg.value(QLatin1String("app_min_ver"), QLatin1String("")).toString()) {
        return ERR_VERSION_MISMATCH;
    }

    if (dbSchemaVer != QLatin1String(CURRENT_SCHEMA_VERSION)) {
        return ERR_SCHEMA_MISMATCH;
    }

    return ERR_SUCCESS;
}

S32BIT ConfigDatabase::upgradeSchema(const QString &appDirPath)
{
    QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(CONNECTION_NAME));
    if (!db.isOpen()) { return ERR_FAILURE; }

    /* Read stored schema version. */
    QSqlQuery q(db);
    QString dbSchemaVer;
    if (q.exec(QLatin1String(
            "SELECT db_schema_version FROM config_summary LIMIT 1")) && q.next()) {
        dbSchemaVer = q.value(0).toString();
    }

    /* No row (new DB) or already at current version — no migration needed. */
    if (dbSchemaVer.isEmpty() ||
        dbSchemaVer == QLatin1String(CURRENT_SCHEMA_VERSION)) {
        return ERR_SUCCESS;
    }

    /* Apply sequential migration scripts from Qt resources.
     * Each file may contain multiple statements separated by ';'. */
    static const char * const MIGRATION_PATHS[] = {
        ":/dbScript/migration_1_0_to_2_0.sql",
    };
    static constexpr int MIGRATION_COUNT =
        static_cast<int>(sizeof(MIGRATION_PATHS) / sizeof(MIGRATION_PATHS[0]));

    for (int i = 0; i < MIGRATION_COUNT; ++i) {
        QFile f(QLatin1String(MIGRATION_PATHS[i]));
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue; /* script not yet defined — skip */
        }
        const QString fileContent = QString::fromUtf8(f.readAll());
        f.close();

        const QStringList statements = fileContent.split(QLatin1Char(';'));
        for (const QString &raw : statements) {
            const QString stmt = raw.trimmed();
            if (stmt.isEmpty()) { continue; }
            if (!q.exec(stmt)) {
                LogError("Database", "ConfigDatabase::upgradeSchema", ERR_FAILURE);
                return ERR_FAILURE;
            }
        }
    }

    Q_UNUSED(appDirPath);
    return ERR_SUCCESS;
}

QString ConfigDatabase::summaryTimestamp()
{
    const QSqlDatabase db =
        QSqlDatabase::database(QLatin1String(CONNECTION_NAME), false);
    if (!db.isOpen()) { return QString(); }

    QSqlQuery q(db);
    if (q.exec(QLatin1String("SELECT timestamp FROM config_summary LIMIT 1")) &&
        q.next()) {
        return q.value(0).toString();
    }
    return QString();
}
