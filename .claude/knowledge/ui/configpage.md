# UI Knowledge: Configuration Page + Role Update

## Scope
Phase 5, Part 10 + Phase 2 update.  Implements a 3-role navigation system (USER/ADMIN/DEVELOPER)
and the Configuration Page for communication setup, interlock threshold, and DAC value management.

---

## Role System Update

### Roles
| Role | Level | Credential |
|---|---|---|
| USER | 0 | user / user |
| ADMIN | 1 | admin / admin |
| DEVELOPER | 2 | developer / developer |

---

## Configuration Database Schema (v2.0)

### New columns in config_adc
```
min_threshold_reg_addr   VARCHAR(4)  NOT NULL DEFAULT '0000'
max_threshold_reg_addr   VARCHAR(4)  NOT NULL DEFAULT '0000'
```

### New tables
**config_interlock_limits** — user-set thresholds per ADC parameter
**config_dac_runtime** — user-set DAC output values

---

## ConfigurationPage

### Files
| File | Purpose |
|---|---|
| `ui/dp_app_configpage.ui` | QWidget root; vertical splitter + footer |
| `ui/dp_app_configpage.h` | ConfigurationPage class declaration |
| `ui/dp_app_configpage.cpp` | Load, validate, update, verify, comm config |

### Layout (Phase 2 — 3 tabs)
```
ConfigurationPage : QWidget
└── QVBoxLayout (margin=4)
    ├── QSplitter (splitterMain, Qt::Vertical)
    │   ├── QTabWidget (tabWidget)
    │   │   ├── Tab 0 "Communication Configuration" (NEW)
    │   │   │   ├── QHBoxLayout with two QGroupBoxes:
    │   │   │   │   ├── "Configuration Port": edtConfigPortName, cmbConfigBaud,
    │   │   │   │   │     cmbConfigDataBits, cmbConfigStopBits, cmbConfigParity
    │   │   │   │   └── "Health Port": edtHealthPortName, cmbHealthBaud,
    │   │   │   │         cmbHealthDataBits, cmbHealthStopBits, cmbHealthParity
    │   │   │   └── Apply button (btnCommApply) — saves to settings.ini + reconfigures ports
    │   │   ├── Tab 1 "Interlock Limits"
    │   │   │   └── QTableWidget (tblInterlockLimits) — 6 columns (Status col REMOVED)
    │   │   │       Parameter Name(180) | Unit(80) | Allowed Min(120) | Allowed Max(120)
    │   │   │       | User Minimum [QSpinBox](120) | User Maximum [QSpinBox](120)
    │   │   └── Tab 2 "DAC Configuration"
    │   │       └── QTableWidget (tblDacConfig) — 5 columns (Status col REMOVED)
    │   │           Parameter Name(180) | Unit(80) | Allowed Min(120) | Allowed Max(120)
    │   │           | User Value [QSpinBox](120)
    │   └── QGroupBox (grpLiveLog) — title: "Configuration Status"
    │       └── QPlainTextEdit (edtLiveLog, readOnly, NoWrap, maxBlockCount=1000)
    └── QFrame (ftrBar, fixed h=36)
        └── QHBoxLayout
            ├── QLabel (lblFooterStatus)
            ├── [spacer]
            ├── QPushButton (btnUpdate)
            └── QPushButton (btnVerify)
```

### Communication Configuration tab (Tab 0)
- Fields per port: Port Name (QLineEdit), Baud Rate (QComboBox: 9600–230400), Data Bits (7/8), Stop Bits (1/2), Parity (None/Even/Odd).
- Loaded from `settings.ini [CommPort]` in constructor via `loadCommConfig()`.
- Apply button (`btnCommApply` → `onBtnCommApplyClicked()`):
  1. Validates port names are non-empty.
  2. Builds `SerialPort::Config` from UI selections.
  3. Calls `m_wrapper->configurePort()` for both ports.
  4. Calls `m_wrapper->closeXxxPort()` then `m_wrapper->openXxxPort()`.
  5. Saves all values to `settings.ini [CommPort]` via QSettings.
  6. Appends result to Configuration Status panel.
- `settingsPath()` returns `QCoreApplication::applicationDirPath() + "/settings.ini"`.

### settings.ini keys (Phase 2 additions)
```ini
[General]
board_id=0x0000

[CommPort]
config_port_name=COM1
config_port_baud=115200
config_port_databits=8
config_port_stopbits=1
config_port_parity=none
health_port_name=COM2
health_port_baud=115200
health_port_databits=8
health_port_stopbits=1
health_port_parity=none
```

### Column widths (fixed, no stretch)
| Column | Width |
|--------|-------|
| Parameter Name | 180 px (left-aligned) |
| Unit | 80 px (center-aligned) |
| Allowed Minimum / Maximum | 120 px (center-aligned) |
| User Minimum / Maximum / Value | 120 px (center-aligned, QSpinBox) |

### Update sequence (Tabs 1 and 2)
1. `validateAll()` — checks all rows
2. `executeHardwareWrite()` — writes min/max thresh via `writeRegister`, DAC via `updateDacValue`
3. `saveToDatabase()` — UPSERT config_interlock_limits + config_dac_runtime + saveSummary()

### Configuration Status panel
Renamed from "Live Log". All operational events appended.
Format: `hh:mm:ss:zzz;parameter_name;written_value;readback_value;MATCH/MISMATCH`

### File logging
`writeLogEntry(line)` opens per-session file on first call:
- Path: `<appDir>/Reports/<yyyy-MM-dd>/dp_app_configuration_<hhmmss>.log`
