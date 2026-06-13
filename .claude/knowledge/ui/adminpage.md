# UI Knowledge: AdminPage (Administrator Panel)

## Purpose
Top-level coordinator for the Phase 5 administrator configuration panel.
Contains a QTabWidget with 4 tabs, one per hardware I/O type.
Handles database open/switch lifecycle; delegates CRUD to each tab page.

## Files
- `ui/dp_app_adminpage.ui`  — QWidget with QVBoxLayout → QTabWidget (tabWidget)
- `ui/dp_app_adminpage.h`
- `ui/dp_app_adminpage.cpp`

## Class
`AdminPage` : `QWidget`

## Tab Pages (added programmatically in constructor)
| Tab Index | Label | Class | Table |
|-----------|-------|-------|-------|
| 0 | ADC Configuration | `AdcConfigPage` | `config_adc` |
| 1 | DAC Configuration | `DacConfigPage` | `config_dac` |
| 2 | Discrete Output | `DiscreteOutPage` | `config_discrete_out` |
| 3 | Discrete Input | `DiscreteInPage` | `config_discrete_in` |

## Lifecycle
1. Constructor calls `openDatabase(ConfigDatabase::buildFilePath(appDir))`.
2. `openDatabase()`: `ConfigDatabase::open()` → `createTables()` → `refreshFromDatabase()` on all 4 tabs.
3. Each tab emits `sigLoadRequested(path)` → AdminPage `onLoadRequested()`.
4. `onLoadRequested()`: `ConfigDatabase::close()` → `openDatabase(newPath)`.
5. Destructor: `ConfigDatabase::close()` → `delete m_ui`.

## Cross-Tab Load Signal Flow
```
Tab::btnLoad clicked
  → Tab::onLoadClicked()
  → QFileDialog
  → emit sigLoadRequested(path)
  → AdminPage::onLoadRequested(path)
  → ConfigDatabase::close()
  → openDatabase(path)         [open, createTables, refreshAll]
```

## stkPages Integration (HomeWindow)
`HomeWindow` replaces the `pageAdministrator` placeholder widget at `stkPages[0]`
with a live `AdminPage` instance during construction:
```cpp
AdminPage *adminPage = new AdminPage(this);
QWidget *placeholder = m_ui->stkPages->widget(0);
m_ui->stkPages->removeWidget(placeholder);
placeholder->deleteLater();
m_ui->stkPages->insertWidget(0, adminPage);
```
Visible only when the authenticated user is `"admin"` (case-insensitive).

## Tab Page Pattern (all 4 tabs)
- Left panel: `QTableView tblParameters` — 3 visible cols (ID 40px, Seq No 60px, Name stretch)
- Right panel: `QScrollArea scrProperties` → `QFormLayout` — full field editor
- Button bar: btnAdd | btnDelete | btnDuplicate | [stretch] | btnSave | btnLoad
- Model: `QSqlTableModel` (read/display only); writes via direct `QSqlQuery`
- Hex fields: `QRegularExpressionValidator([0-9A-Fa-f]{0,4})` + uppercase-on-edit lambda
- Validation: name non-empty, min ≤ max (ADC/DAC), hex length == 4, seq_no unique in table

## ADC-specific fields
`edtObsValueRegAddr`, `edtErrValueRegAddr`, `edtInterlockRegAddr`,
`edtBypassRegAddr`, `edtInterlockResetRegAddr` (5 hex), `spbInterlockStatusBit`,
`spbBypassBit`, `spbResetBit` (bits 1–16)

## DAC-specific fields
`edtSetValueRegAddr`, `edtDacEnableRegAddr` (2 hex), `spbDacEnableBit` (1–16)

## DiscreteOut-specific fields
`edtEnableRegAddr`, `edtStatusRegAddr` (2 hex), `spbEnableBit`, `spbStatusBit` (1–16)

## DiscreteIn-specific fields
`edtStatusRegAddr` (1 hex), `spbStatusBit` (1–16)

## Duplicate Name Truncation Rule
Max name length is 20. Duplicate appends `"_cp"` (3 chars):
```cpp
baseName.left(20 - 3) + "_cp"
```

## Dependencies
- `module/configdb/dp_app_configdb.h` — database utility
- `Qt6::Sql` (QSqlTableModel, QSqlQuery, QSqlDatabase, QSqlRecord)
