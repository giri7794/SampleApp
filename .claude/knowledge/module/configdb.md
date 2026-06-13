# Module Knowledge: configdb

## Purpose
Static utility class managing the SQLite configuration database lifecycle.
No instances — all methods are static. Constructor and destructor deleted.

## Files
- `module/configdb/dp_app_configdb.h`
- `module/configdb/dp_app_configdb.cpp`

## Class
`ConfigDatabase`

## Named Connection
`"dp_cfg_db"` — used as `QSqlDatabase::database(CONNECTION_NAME)` in all tab pages.

## Key Methods
| Method | Description |
|--------|-------------|
| `open(filePath)` | Opens QSQLITE database at `filePath`; returns 0 on success |
| `close()` | Destroys inner QSqlDatabase copy then calls `removeDatabase()` |
| `createTables()` | Runs 4 `CREATE TABLE IF NOT EXISTS` statements |
| `buildFilePath(appDirPath)` | Reads `settings.ini` via QSettings; builds `{id}_{type}_{maj}_{min}.cfg` |
| `isOpen()` | Queries connection without creating it (`false` flag) |

## Database File Naming
Read from `settings.ini` (copied to build dir via `configure_file`):
```
[General]
product_id=DP-APP-1234
prod_type_id=01
app_maj_ver=0
app_min_ver=01
```
Resulting filename: `DP-APP-1234_01_0_01.cfg`

## Tables Created
| Table | Columns |
|-------|---------|
| `config_adc` | 15 (parameter_id PK AUTOINCREMENT, sequence_no, parameter_name VARCHAR(20), unit VARCHAR(10), minimum/maximum DOUBLE, eu_expression VARCHAR(20), 5×hex reg_addr VARCHAR(4), 3×bit INTEGER 1–16) |
| `config_dac` | 10 (parameter_id, sequence_no, parameter_name, unit, minimum, maximum, eu_expression, set_value_reg_addr, dac_enable_reg_addr, dac_enable_bit) |
| `config_discrete_out` | 7 (parameter_id, sequence_no, parameter_name, enable_reg_addr, enable_bit, status_reg_addr, status_bit) |
| `config_discrete_in` | 5 (parameter_id, sequence_no, parameter_name, status_reg_addr, status_bit) |

## Qt Module Dependency
`Qt6::Sql` — linked in CMakeLists.txt.

## Thread Safety
Not thread-safe. All database access occurs on the main/UI thread only.

## close() Safety Pattern
```cpp
{
    QSqlDatabase db = QSqlDatabase::database(CONNECTION_NAME, false);
    db.close();
}   // db copy destroyed here — required before removeDatabase()
QSqlDatabase::removeDatabase(CONNECTION_NAME);
```
