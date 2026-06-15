/**
 * @file test_configdb.cpp
 * @brief Unit tests for the ConfigDatabase module.
 *
 * Covers:
 *   - open/close lifecycle
 *   - isOpen() state tracking
 *   - createTables() — all required tables are created
 *   - INSERT / SELECT / UPDATE / DELETE on config_adc (representative CRUD)
 *   - INSERT / SELECT on config_dac
 *   - INSERT / SELECT on config_discrete_out
 *   - INSERT / SELECT on config_discrete_in
 *   - Double-open is safe (close + open)
 *   - Reopening the same file preserves data
 *
 * Uses a QTemporaryFile as the database path so the test is self-cleaning.
 * Requires Qt6::Sql.
 */

#include <QtTest>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTemporaryFile>
#include <QVariant>

#include "module/configdb/dp_app_configdb.h"
#include "module/logging/dp_wrp_loggingpro.h"

/* ------------------------------------------------------------------ */
/* Helpers                                                             */
/* ------------------------------------------------------------------ */

static QString tempDbPath()
{
    /* Create, close, and return the path so SQLite can open it by name. */
    QTemporaryFile f;
    f.setFileTemplate(QDir::tempPath() + QLatin1String("/test_configdb_XXXXXX.cfg"));
    f.setAutoRemove(false); /* we delete it ourselves in cleanup */
    if (!f.open()) { return QString(); }
    const QString path = f.fileName();
    f.close();
    return path;
}

/* ------------------------------------------------------------------ */
/* Test class                                                          */
/* ------------------------------------------------------------------ */

class TestConfigDb : public QObject
{
    Q_OBJECT

private:
    QString m_dbPath;

private slots:

    void initTestCase()
    {
        InitializeLogging("test_configdb", ".");
        m_dbPath = tempDbPath();
        QVERIFY(!m_dbPath.isEmpty());
    }

    void cleanupTestCase()
    {
        ConfigDatabase::close();
        ShutdownLogging();
        QFile::remove(m_dbPath);
    }

    void cleanup()
    {
        ConfigDatabase::close();
    }

    /* ---------------------------------------------------------------- */
    /* Lifecycle                                                         */
    /* ---------------------------------------------------------------- */

    void open_validPath_returnsSuccess()
    {
        const S32BIT rc = ConfigDatabase::open(m_dbPath);
        QCOMPARE(rc, ERR_SUCCESS);
        QVERIFY(ConfigDatabase::isOpen());
    }

    void close_afterOpen_isNotOpen()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::close();
        QVERIFY(!ConfigDatabase::isOpen());
    }

    void close_whenNotOpen_isNoOp()
    {
        /* Should not crash or assert when called without a prior open. */
        ConfigDatabase::close();
        QVERIFY(!ConfigDatabase::isOpen());
    }

    void open_afterClose_reopensSuccessfully()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::close();
        const S32BIT rc = ConfigDatabase::open(m_dbPath);
        QCOMPARE(rc, ERR_SUCCESS);
        QVERIFY(ConfigDatabase::isOpen());
    }

    /* ---------------------------------------------------------------- */
    /* createTables                                                      */
    /* ---------------------------------------------------------------- */

    void createTables_returnsSuccess()
    {
        ConfigDatabase::open(m_dbPath);
        const S32BIT rc = ConfigDatabase::createTables();
        QCOMPARE(rc, ERR_SUCCESS);
    }

    void createTables_adcTableExists()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));
        QVERIFY(db.tables().contains(QLatin1String("config_adc")));
    }

    void createTables_dacTableExists()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));
        QVERIFY(db.tables().contains(QLatin1String("config_dac")));
    }

    void createTables_discreteOutTableExists()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));
        QVERIFY(db.tables().contains(QLatin1String("config_discrete_out")));
    }

    void createTables_discreteInTableExists()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));
        QVERIFY(db.tables().contains(QLatin1String("config_discrete_in")));
    }

    void createTables_summaryTableExists()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));
        QVERIFY(db.tables().contains(QLatin1String("config_summary")));
    }

    void createTables_idempotent()
    {
        /* Second call to createTables must not fail (IF NOT EXISTS). */
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        const S32BIT rc = ConfigDatabase::createTables();
        QCOMPARE(rc, ERR_SUCCESS);
    }

    /* ---------------------------------------------------------------- */
    /* config_adc CRUD                                                  */
    /* ---------------------------------------------------------------- */

    void adcTable_insertAndSelect()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));

        QSqlQuery q(db);
        QVERIFY(q.exec(QLatin1String(
            "INSERT INTO config_adc "
            "(sequence_no, parameter_name, unit, minimum, maximum, eu_expression,"
            " obs_value_reg_addr, err_value_reg_addr, interlock_reg_addr,"
            " interlock_status_bit, bypass_reg_addr, bypass_bit,"
            " interlock_reset_reg_addr, reset_bit,"
            " min_threshold_reg_addr, max_threshold_reg_addr) "
            "VALUES (1, 'Pressure', 'Bar', 0.0, 100.0, 'x * 40',"
            " '1000', '1001', '1002', 1, '1003', 2, '1004', 3, '1005', '1006')")));

        const int newId = q.lastInsertId().toInt();
        QVERIFY(newId > 0);

        QSqlQuery sel(db);
        sel.prepare(QLatin1String(
            "SELECT parameter_name, unit, minimum, maximum, eu_expression "
            "FROM config_adc WHERE parameter_id=?"));
        sel.addBindValue(newId);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toString(), QLatin1String("Pressure"));
        QCOMPARE(sel.value(1).toString(), QLatin1String("Bar"));
        QVERIFY(std::abs(sel.value(2).toDouble() - 0.0)   < 1e-9);
        QVERIFY(std::abs(sel.value(3).toDouble() - 100.0) < 1e-9);
        QCOMPARE(sel.value(4).toString(), QLatin1String("x * 40"));
    }

    void adcTable_update()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));

        QSqlQuery ins(db);
        ins.exec(QLatin1String(
            "INSERT INTO config_adc "
            "(sequence_no, parameter_name, unit, minimum, maximum, eu_expression,"
            " obs_value_reg_addr, err_value_reg_addr, interlock_reg_addr,"
            " interlock_status_bit, bypass_reg_addr, bypass_bit,"
            " interlock_reset_reg_addr, reset_bit,"
            " min_threshold_reg_addr, max_threshold_reg_addr) "
            "VALUES (2, 'Temp', 'C', -40.0, 150.0, 'x',"
            " '2000','2001','2002',1,'2003',1,'2004',1,'2005','2006')"));
        const int id = ins.lastInsertId().toInt();

        QSqlQuery upd(db);
        upd.prepare(QLatin1String(
            "UPDATE config_adc SET parameter_name=?, maximum=? WHERE parameter_id=?"));
        upd.addBindValue(QLatin1String("Temperature"));
        upd.addBindValue(200.0);
        upd.addBindValue(id);
        QVERIFY(upd.exec());
        QCOMPARE(upd.numRowsAffected(), 1);

        QSqlQuery sel(db);
        sel.prepare(QLatin1String(
            "SELECT parameter_name, maximum FROM config_adc WHERE parameter_id=?"));
        sel.addBindValue(id);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toString(), QLatin1String("Temperature"));
        QVERIFY(std::abs(sel.value(1).toDouble() - 200.0) < 1e-9);
    }

    void adcTable_delete()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));

        QSqlQuery ins(db);
        ins.exec(QLatin1String(
            "INSERT INTO config_adc "
            "(sequence_no, parameter_name, unit, minimum, maximum, eu_expression,"
            " obs_value_reg_addr, err_value_reg_addr, interlock_reg_addr,"
            " interlock_status_bit, bypass_reg_addr, bypass_bit,"
            " interlock_reset_reg_addr, reset_bit,"
            " min_threshold_reg_addr, max_threshold_reg_addr) "
            "VALUES (99, 'ToDelete', '', 0.0, 1.0, 'x',"
            " '0000','0000','0000',1,'0000',1,'0000',1,'0000','0000')"));
        const int id = ins.lastInsertId().toInt();
        QVERIFY(id > 0);

        QSqlQuery del(db);
        del.prepare(QLatin1String("DELETE FROM config_adc WHERE parameter_id=?"));
        del.addBindValue(id);
        QVERIFY(del.exec());
        QCOMPARE(del.numRowsAffected(), 1);

        QSqlQuery sel(db);
        sel.prepare(QLatin1String(
            "SELECT COUNT(*) FROM config_adc WHERE parameter_id=?"));
        sel.addBindValue(id);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toInt(), 0);
    }

    /* ---------------------------------------------------------------- */
    /* config_dac CRUD                                                  */
    /* ---------------------------------------------------------------- */

    void dacTable_insertAndSelect()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));

        QSqlQuery q(db);
        QVERIFY(q.exec(QLatin1String(
            "INSERT INTO config_dac "
            "(sequence_no, parameter_name, unit, minimum, maximum, eu_expression,"
            " set_value_reg_addr, dac_enable_reg_addr, dac_enable_bit) "
            "VALUES (1, 'VoltageOut', 'V', 0.0, 10.0, 'x', '3000', '3001', 4)")));

        const int id = q.lastInsertId().toInt();
        QVERIFY(id > 0);

        QSqlQuery sel(db);
        sel.prepare(QLatin1String(
            "SELECT parameter_name, unit, dac_enable_bit FROM config_dac WHERE parameter_id=?"));
        sel.addBindValue(id);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toString(), QLatin1String("VoltageOut"));
        QCOMPARE(sel.value(1).toString(), QLatin1String("V"));
        QCOMPARE(sel.value(2).toInt(), 4);
    }

    /* ---------------------------------------------------------------- */
    /* config_discrete_out CRUD                                         */
    /* ---------------------------------------------------------------- */

    void discreteOutTable_insertAndSelect()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));

        QSqlQuery q(db);
        QVERIFY(q.exec(QLatin1String(
            "INSERT INTO config_discrete_out "
            "(sequence_no, parameter_name, enable_reg_addr, enable_bit,"
            " status_reg_addr, status_bit) "
            "VALUES (1, 'Valve1', '4000', 5, '4001', 6)")));

        const int id = q.lastInsertId().toInt();
        QVERIFY(id > 0);

        QSqlQuery sel(db);
        sel.prepare(QLatin1String(
            "SELECT parameter_name, enable_bit, status_bit "
            "FROM config_discrete_out WHERE parameter_id=?"));
        sel.addBindValue(id);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toString(), QLatin1String("Valve1"));
        QCOMPARE(sel.value(1).toInt(), 5);
        QCOMPARE(sel.value(2).toInt(), 6);
    }

    /* ---------------------------------------------------------------- */
    /* config_discrete_in CRUD                                          */
    /* ---------------------------------------------------------------- */

    void discreteInTable_insertAndSelect()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();
        QSqlDatabase db = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));

        QSqlQuery q(db);
        QVERIFY(q.exec(QLatin1String(
            "INSERT INTO config_discrete_in "
            "(sequence_no, parameter_name, status_reg_addr, status_bit) "
            "VALUES (1, 'LimitSwitch', '5000', 7)")));

        const int id = q.lastInsertId().toInt();
        QVERIFY(id > 0);

        QSqlQuery sel(db);
        sel.prepare(QLatin1String(
            "SELECT parameter_name, status_bit "
            "FROM config_discrete_in WHERE parameter_id=?"));
        sel.addBindValue(id);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toString(), QLatin1String("LimitSwitch"));
        QCOMPARE(sel.value(1).toInt(), 7);
    }

    /* ---------------------------------------------------------------- */
    /* Data persistence                                                  */
    /* ---------------------------------------------------------------- */

    void reopenPreservesData()
    {
        ConfigDatabase::open(m_dbPath);
        ConfigDatabase::createTables();

        int savedId = -1;
        {
            /* Scope the db copy so it is destroyed before close(). */
            QSqlDatabase db = QSqlDatabase::database(
                QLatin1String(ConfigDatabase::CONNECTION_NAME));
            QSqlQuery ins(db);
            ins.exec(QLatin1String(
                "INSERT INTO config_adc "
                "(sequence_no, parameter_name, unit, minimum, maximum, eu_expression,"
                " obs_value_reg_addr, err_value_reg_addr, interlock_reg_addr,"
                " interlock_status_bit, bypass_reg_addr, bypass_bit,"
                " interlock_reset_reg_addr, reset_bit,"
                " min_threshold_reg_addr, max_threshold_reg_addr) "
                "VALUES (50, 'PersistTest', 'K', 0.0, 500.0, 'x',"
                " 'A000','A001','A002',1,'A003',1,'A004',1,'A005','A006')"));
            savedId = ins.lastInsertId().toInt();
        }
        QVERIFY(savedId > 0);

        ConfigDatabase::close();

        /* Reopen and verify the record is still there. */
        QCOMPARE(ConfigDatabase::open(m_dbPath), ERR_SUCCESS);
        QSqlDatabase db2 = QSqlDatabase::database(
            QLatin1String(ConfigDatabase::CONNECTION_NAME));
        QSqlQuery sel(db2);
        sel.prepare(QLatin1String(
            "SELECT parameter_name FROM config_adc WHERE parameter_id=?"));
        sel.addBindValue(savedId);
        QVERIFY(sel.exec());
        QVERIFY(sel.next());
        QCOMPARE(sel.value(0).toString(), QLatin1String("PersistTest"));
    }
};

QTEST_GUILESS_MAIN(TestConfigDb)
#include "test_configdb.moc"
