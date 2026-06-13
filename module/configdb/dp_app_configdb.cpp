/**
 * @file dp_app_configdb.cpp
 * @brief Configuration database connection manager implementation.
 */

#include "dp_app_configdb.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSettings>

/* ------------------------------------------------------------------ */
/* Constants                                                           */
/* ------------------------------------------------------------------ */

const char * const ConfigDatabase::CONNECTION_NAME = "dp_cfg_db";

static const char * const CREATE_STMTS[] = {

    "CREATE TABLE IF NOT EXISTS config_adc ("
    "  parameter_id             INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no              INTEGER     NOT NULL DEFAULT 0,"
    "  parameter_name           VARCHAR(20) NOT NULL DEFAULT '',"
    "  unit                     VARCHAR(10) NOT NULL DEFAULT '',"
    "  minimum                  DOUBLE      NOT NULL DEFAULT 0.0,"
    "  maximum                  DOUBLE      NOT NULL DEFAULT 0.0,"
    "  eu_expression            VARCHAR(20) NOT NULL DEFAULT '',"
    "  obs_value_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  err_value_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  interlock_reg_addr       VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  interlock_status_bit     INTEGER     NOT NULL DEFAULT 1,"
    "  bypass_reg_addr          VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  bypass_bit               INTEGER     NOT NULL DEFAULT 1,"
    "  interlock_reset_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  reset_bit                INTEGER     NOT NULL DEFAULT 1"
    ")",

    "CREATE TABLE IF NOT EXISTS config_dac ("
    "  parameter_id         INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no          INTEGER     NOT NULL DEFAULT 0,"
    "  parameter_name       VARCHAR(20) NOT NULL DEFAULT '',"
    "  unit                 VARCHAR(10) NOT NULL DEFAULT '',"
    "  minimum              DOUBLE      NOT NULL DEFAULT 0.0,"
    "  maximum              DOUBLE      NOT NULL DEFAULT 0.0,"
    "  eu_expression        VARCHAR(20) NOT NULL DEFAULT '',"
    "  set_value_reg_addr   VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  dac_enable_reg_addr  VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  dac_enable_bit       INTEGER     NOT NULL DEFAULT 1"
    ")",

    "CREATE TABLE IF NOT EXISTS config_discrete_out ("
    "  parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no     INTEGER     NOT NULL DEFAULT 0,"
    "  parameter_name  VARCHAR(20) NOT NULL DEFAULT '',"
    "  enable_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  enable_bit      INTEGER     NOT NULL DEFAULT 1,"
    "  status_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  status_bit      INTEGER     NOT NULL DEFAULT 1"
    ")",

    "CREATE TABLE IF NOT EXISTS config_discrete_in ("
    "  parameter_id    INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  sequence_no     INTEGER     NOT NULL DEFAULT 0,"
    "  parameter_name  VARCHAR(20) NOT NULL DEFAULT '',"
    "  status_reg_addr VARCHAR(4)  NOT NULL DEFAULT '0000',"
    "  status_bit      INTEGER     NOT NULL DEFAULT 1"
    ")"
};

static constexpr int CREATE_STMT_COUNT =
    static_cast<int>(sizeof(CREATE_STMTS) / sizeof(CREATE_STMTS[0]));

/* ------------------------------------------------------------------ */
/* ConfigDatabase                                                      */
/* ------------------------------------------------------------------ */

S32BIT ConfigDatabase::open(const QString &filePath)
{
    QSqlDatabase db = QSqlDatabase::addDatabase(
        QLatin1String("QSQLITE"), QLatin1String(CONNECTION_NAME));
    db.setDatabaseName(filePath);
    if (!db.open()) {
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
