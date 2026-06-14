# UI Knowledge: MaintenancePage (Maintenance Panel)

## Purpose
Admin-only top-level container for Phase 5.7 maintenance operations.
Hosts a QTabWidget with three tabs, each a separate QWidget subclass.
Access is enforced at navigation level in HomeWindow (`adminOnly = true`).

## Files
| File | Purpose |
|------|---------|
| `ui/dp_app_maintenancepage.ui` | QWidget with QVBoxLayout → QTabWidget |
| `ui/dp_app_maintenancepage.h` | MaintenancePage class declaration |
| `ui/dp_app_maintenancepage.cpp` | Constructor wires tabs into tabWidget |
| `ui/dp_app_mntmanualtab.ui` | Manual Operations tab layout |
| `ui/dp_app_mntmanualtab.h` | MntManualTab class declaration |
| `ui/dp_app_mntmanualtab.cpp` | Sequence SM, R/W, CSV, log file |
| `ui/dp_app_mnterrorlogtab.ui` | Error Log browser layout |
| `ui/dp_app_mnterrorlogtab.h` | MntErrorLogTab class declaration |
| `ui/dp_app_mnterrorlogtab.cpp` | File list + table loader |
| `ui/dp_app_mntactionlogtab.ui` | Action Log browser layout |
| `ui/dp_app_mntactionlogtab.h` | MntActionLogTab class declaration |
| `ui/dp_app_mntactionlogtab.cpp` | File list + table loader |

## Classes

### MaintenancePage : QWidget
Constructor signature: `explicit MaintenancePage(const QString &username, Communication *comm, QWidget *parent)`  
Owns the QTabWidget; adds tabs programmatically (pattern matches AdminPage).

### MntManualTab : QWidget
Constructor signature: `explicit MntManualTab(const QString &username, Communication *comm, QWidget *parent)`

**Layout (from .ui):**
```
QSplitter (vertical, splitterMain)
├── QSplitter (horizontal, splitterTop)
│   ├── QGroupBox grpSequence
│   │   ├── Button bar: btnAddRow, btnDeleteRow, | btnImport, btnExport, | btnGo, btnHold, btnStop
│   │   └── QTableWidget tblSequence (6 columns)
│   └── QGroupBox grpRegRW (maxWidth=260)
│       ├── rdoRead, rdoWrite
│       ├── edtRegAddress, edtWriteData (hex, 4 chars), edtResult (read-only)
│       └── btnExecute
└── QGroupBox grpLiveLog
    └── QPlainTextEdit edtLiveLog (read-only, NoWrap, maxBlockCount=500)
```

**Sequence table columns:**
| # | Name | Widget | Range |
|---|------|--------|-------|
| 0 | Action | QComboBox | READ / WRITE |
| 1 | Register | QTableWidgetItem | 4 hex chars |
| 2 | Data | QTableWidgetItem | 4 hex chars |
| 3 | Delay_ms | QSpinBox | 10–5000, default 200 |
| 4 | Data_Count | QSpinBox | 1–65535, default 1 |
| 5 | Seq_Name | QTableWidgetItem | max 4 chars |

**Sequence execution state machine:**
```
Idle    ──[Go]──────────────────────► Running
Running ──[Hold]────────────────────► Paused
Paused  ──[Go (resume)]─────────────► Running
Running ──[Stop / last row done]────► Idle (cursor reset to 0)
Paused  ──[Stop]────────────────────► Idle (cursor reset to 0)
```
Driven by a single-shot `QTimer *m_seqTimer`. `onSequenceTimer()` executes current row, then starts timer for `Delay_ms` before the next row. `applySeqState(Idle)` calls `closeMaintenanceLog()`.

**Maintenance log file:**
- Path: `<reportsDir>/<yyyy-MM-dd>/<productId>_SEQ<name>_<hhmmss>.log`
- Opened on Go, closed on Idle (Stop or completion)
- Format: `hh:mm:ss:zzz;<Op>;<Register>;<Data>;<Status>`
- Operations: `READ`, `WRITE`, `FILE_IMPORT`, `FILE_EXPORT`, `ERROR`

**CSV import/export:**
- Delimiter: `;`
- Header: `Action;RegisterAddress;Data;Delay_ms;Data_Count;Sequence_Name`
- Import: validates hex fields, clamps numeric ranges, skips invalid rows, reports count
- Export: always writes header; reads cell widgets via `qobject_cast<QComboBox*>` / `qobject_cast<QSpinBox*>`

### MntErrorLogTab : QWidget
Splitter: top = directory bar (`lblErrorDir`, `btnBrowseError`) + `lstErrorFiles`; bottom = `tblErrorLog` (4 cols).  
File filter: `*_error_*.log`. Entries displayed newest-first (file content is reversed on load).

### MntActionLogTab : QWidget
Splitter: top = directory bar (`lblActionDir`, `btnBrowseAction`) + `lstActionFiles`; bottom = `tblActionLog` (5 cols).  
File filter: `*_actions_*.log`. Entries displayed newest-first.

## HomeWindow Integration
`HomeWindow::NAV_ENTRIES[3]` (Maintenance) changed to `adminOnly = true`.

`HomeWindow` constructor:
1. Creates `m_comm = std::make_unique<Communication>()` (member `std::unique_ptr<Communication> m_comm`).
2. Replaces `stkPages[3]` placeholder with `new MaintenancePage(m_username, m_comm.get(), this)`.

## Logging Module Changes (Phase 5.7)
File naming changed to include `_001` suffix:
- `dp_app_actions_<hhmmss>_001.log`, `_002.log`, …
- `dp_app_error_<hhmmss>_001.log`, `_002.log`, …

Rotation: when file reaches 10 MB, flush/close, increment index, open next file.  
New session state stored in anonymous namespace: `s_productId`, `s_dailyDirStr`, `s_actionBaseTime`, `s_actionFileIndex`, `s_errorFileIndex`.

## Dependencies
- `module/communication/dp_app_communication.h` (MntManualTab, HomeWindow)
- `common/Types.h` (U16BIT for readRegister)
- Qt6: Widgets, QSettings, QDir, QFileDialog, QMessageBox, QHeaderView, QTimer
- `<fstream>` (maintenance log file in MntManualTab)
- `<algorithm>` (std::reverse for newest-first display)

## Username Propagation
```
HomeWindow(m_username)
  └── MaintenancePage(m_username, m_comm.get())
        └── MntManualTab(m_username, comm)  ← stores m_username for future log records
```
