# Module Knowledge: configdb

## Purpose
Static utility class managing the SQLite configuration database lifecycle.
No instances — all methods are static. Constructor and destructor deleted.

## Files
- `module/configdb/dp_app_configdb.h`
- `module/configdb/dp_app_configdb.cpp`

## Class
`ConfigDatabase`

## Constants
| Constant | Value | Description |
|----------|-------|-------------|
| `CONNECTION_NAME` | `"dp_cfg_db"` | Named connection used by all QSqlTableModel/QSqlQuery instances |
| `CURRENT_SCHEMA_VERSION` | `"1.0"` | Current schema version string written to config_summary |

## Key Methods

### Connection Lifecycle
| Method | Description |
|--------|-------------|
| `open(filePath)` | Opens QSQLITE database at `filePath`; returns ERR_SUCCESS or ERR_FAILURE |
| `close()` | Destroys inner QSqlDatabase copy then calls `removeDatabase()` |
| `createTables()` | Runs 5 `CREATE TABLE IF NOT EXISTS` statements (4 config tables + config_summary) |
| `buildFilePath(appDirPath)` | Reads `settings.ini`; constructs `{appDir}/{productId}_{prodTypeId}_{appMajVer}_{appMinVer}.cfg` |
| `isOpen()` | Queries connection without creating it (`false` flag) |

### Schema Version Management
| Method | Description |
|--------|-------------|
| `saveSummary(appDirPath)` | DELETE+INSERT single row in config_summary with identity fields, timestamp, JSON counts |
| `checkCompatibility(appDirPath)` | Compares config_summary vs settings.ini; returns SUCCESS/PRODUCT_MISMATCH/VERSION_MISMATCH/SCHEMA_MISMATCH |
| `upgradeSchema(appDirPath)` | Applies sequential Qt resource migration SQL scripts if DB schema is older than current |
| `summaryTimestamp()` | Returns the timestamp string from config_summary, or empty string |

## openDatabase() call sequence (AdminPage)
```
open()
createTables()        ← all 5 tables, including config_summary
upgradeSchema()       ← no-op for v1.0; applies migrations for older schemas
saveSummary()         ← writes/refreshes config_summary with current counts + timestamp
refreshFromDatabase() ← on all 4 tabs
updateFooter()        ← shows compatibility result, schema version, timestamp
```

## Database File Naming
Read from `settings.ini` (copied to build dir via `configure_file`):
```ini
[General]
product_id=DP-APP-1234
prod_type_id=01
app_maj_ver=0
app_min_ver=01
db_schema_version=1.0
```
Resulting filename: `DP-APP-1234_01_0_01.cfg`

## Tables
| Table | Columns |
|-------|---------|
| `config_adc` | 15 (parameter_id PK AUTOINCREMENT, sequence_no, parameter_name VARCHAR(20), unit VARCHAR(10), minimum/maximum DOUBLE, eu_expression VARCHAR(20), 5×hex reg_addr VARCHAR(4), 3×bit INTEGER 1–16) |
| `config_dac` | 10 (parameter_id, sequence_no, parameter_name, unit, minimum, maximum, eu_expression, set_value_reg_addr, dac_enable_reg_addr, dac_enable_bit) |
| `config_discrete_out` | 7 (parameter_id, sequence_no, parameter_name, enable_reg_addr, enable_bit, status_reg_addr, status_bit) |
| `config_discrete_in` | 5 (parameter_id, sequence_no, parameter_name, status_reg_addr, status_bit) |
| `config_summary` | 7 (product_id, prod_type_id, app_maj_ver, app_min_ver, db_schema_version, timestamp, summary_json) — single-row |

## config_summary Pattern
- Always a single row; written via `DELETE FROM config_summary; INSERT INTO config_summary VALUES (...)`.
- `timestamp`: current datetime as `yyyy-MM-dd HH:mm:ss`.
- `summary_json`: `{"schema_version":"1.0","config_adc":N,"config_dac":N,"config_discrete_out":N,"config_discrete_in":N}`.

## checkCompatibility Priority
1. `product_id` + `prod_type_id` → `ERR_PRODUCT_MISMATCH`
2. `app_maj_ver` + `app_min_ver` → `ERR_VERSION_MISMATCH`
3. `db_schema_version` → `ERR_SCHEMA_MISMATCH`
4. No row in config_summary → `ERR_SUCCESS` (new DB)

## Error Codes (ErrorCode.h)
| Code | Value | Meaning |
|------|-------|---------|
| `ERR_PRODUCT_MISMATCH` | -14 | product_id or prod_type_id mismatch |
| `ERR_VERSION_MISMATCH` | -15 | app_maj_ver or app_min_ver mismatch |
| `ERR_SCHEMA_MISMATCH`  | -16 | db_schema_version mismatch |

## Migration Script Structure
Scripts in Qt resources (`resources.qrc`):
- `:/dbScript/create_database.sql` — baseline schema v1.0 (all 5 tables)
- `:/dbScript/migration_1_0_to_1_1.sql` — placeholder (empty body)

`upgradeSchema()` applies scripts from the array sequentially. If a resource file is absent or empty, it is skipped. Add future scripts to the `MIGRATION_PATHS[]` array in `upgradeSchema()`.

## Qt Module Dependency
`Qt6::Sql` — linked in CMakeLists.txt.

## close() Safety Pattern
```cpp
{
    QSqlDatabase db = QSqlDatabase::database(CONNECTION_NAME, false);
    db.close();
}   // db copy destroyed here — required before removeDatabase()
QSqlDatabase::removeDatabase(CONNECTION_NAME);
```

## Thread Safety
Not thread-safe. All database access occurs on the main/UI thread only.
