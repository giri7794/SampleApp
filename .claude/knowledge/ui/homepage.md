# UI Knowledge: HomePage + Register File Generator + Product Wrapper

## Scope
Phase 5, Parts 7–9 + Phase 2 (UI/UX) + Phase 2 Protocol Correction.
Implements the register file generator, product wrapper layer, and the operational Home Screen.

---

## Part 7 — Register File Generator

### Files
| File | Purpose |
|------|---------|
| `module/configdb/dp_app_regfilegenerator.h` | Static generator declaration |
| `module/configdb/dp_app_regfilegenerator.cpp` | Reads all 4 config tables, writes 3 output files |

### API
```cpp
static S32BIT RegisterFileGenerator::generate(const QString &outputDir, const QString &productId);
```
Requires `ConfigDatabase::isOpen()`. Writes to `outputDir` (created with `QDir::mkpath`).

---

## Part 8 — Product Wrapper

### Files
| File | Purpose |
|------|---------|
| `module/communication/dp_wrp_productpro.h` | ProductWrapper class declaration |
| `module/communication/dp_wrp_product.cpp` | Delegates to Communication; adds bit R-M-W |

### API groups
- Port management: `openConfigPort`, `closeConfigPort`, `openHealthPort`, `closeHealthPort`, `configurePort(bool isHealthPort, ...)`
- Board config: `setBoardId(U16BIT)` — sets board ID for health frame validation
- Channel counts: `setChannelCounts(int nAdc, int nDac)` — configures variable-length health frame
- Raw: `readRegister(addr, data)`, `writeRegister(addr, data)`
- ADC: `getAdcValue(obsAddr, raw)`, `getAdcErrorValue(errAddr, raw)`
- Interlock: `resetInterlock`, `enableBypass`, `disableBypass`, `getInterlockStatus`
- DAC: `updateDacValue(setAddr, value)`, `enableDac(enAddr, bit)`, `disableDac(enAddr, bit)`
- Discrete Out: `enableOutput`, `disableOutput`, `getOutputStatus`
- Discrete In: `getInputStatus`
- Health: `readHealth(HealthPacket &frame)` — parses variable-length packet
- Diagnostics: `getLastError()`

---

## Part 9 — Home Screen (Phase 2 Protocol Correction applied)

### Files
| File | Purpose |
|------|---------|
| `ui/dp_app_homepage.h` | `HomePage : QMainWindow` declaration |
| `ui/dp_app_homepage.cpp` | 5 dock widgets, acquisition, auth, LED icons, EU conversion |
| `ui/dp_app_authdialog.h/.cpp` | Modal re-auth challenge dialog |
| `ui/dp_app_interlockdialog.h/.cpp` | Interlock control dialog |
| `ui/dp_app_acquisitionthread.h/.cpp` | QThread polling readHealth() at 10 ms |
| `common/HealthPacket.h` | Variable-length health frame payload struct |

### Dock widget mapping
| Dock | Source table | Columns (fixed widths px) |
|------|-------------|---------|
| Discrete Inputs | config_discrete_in | Parameter Name (180), Status LED (100) |
| System Configuration | config_dac | Parameter Name (180), Unit (80), Set Value (120), Config (100), Fetch (100), Readback (120) |
| Parameter Display | config_adc | Parameter Name (180), Unit (80), Value (120), Status/Interlock button (100) |
| Discrete Outputs | config_discrete_out | Parameter Name (180), ON (100), OFF (100), Status LED (100) |
| Analog Outputs | config_dac | Parameter Name (180), Value (120), Enable (100), Disable (100), Fetch (100) |

### Dock layout
```
+------------------------------------------------------+
| Discrete Inputs      | Parameter Display             |
+----------------------+  (Right dock area, large)     |
| Analog Outputs       |                               |
+----------------------+-------------------------------+
| System Configuration | Discrete Outputs              |
+------------------------------------------------------+
| [Reset] [Read] [Start Acq] [Stop] [Reset Layout]  Config:[LED] Acq:[LED] |
+------------------------------------------------------+
```

### Interlock button — 4 states
| State | Condition | Colour | Text |
|-------|-----------|--------|------|
| 1 | No Bypass + No Interlock | Green `#22a222` | "Interlock" |
| 2 | No Bypass + Interlock active | Red `#cc2222` | \<error value\> |
| 3 | Bypass + No Interlock | Yellow `#ccaa00` | "Bypass" |
| 4 | Bypass + Interlock active | Purple `#882299` | \<error value\> |

- States driven from health packet `interlockStatus` and `bypassStatus` bitmasks.
- **Bit position comes from DB**: `config_adc.interlock_status_bit` (1-indexed) for interlockStatus; `config_adc.bypass_bit` (1-indexed) for bypassStatus. NOT sequential row index.
- Error value read from hardware (`errAddr`) on rising edge of interlock; cached in `m_cachedErrValues[i]`.
- `m_prevIntlkStatus` tracks full previous bitmask for rising-edge detection using the correct bit position.
- `applyInterlockStates(intlkStatus, bypassStatus)` called from `onHealthDataReceived()`.
- `refreshInterlockButtons()` still exists for register-read path (Read button, dialog close).

### DI/DO Status Bit Positions
- DI LED bit position: `config_discrete_in.status_bit` (1-indexed) in `discreteInStatus` bitmask.
- DO LED bit position: `config_discrete_out.status_bit` (1-indexed) in `discreteOutStatus` bitmask.
- NOT sequential index `i` — each channel has its own DB-configured bit.

### LED Status Icons
- Runtime QPainter-generated 14×14 QPixmap circles in anonymous namespace.
- `s_ledGreen` (#22AA22), `s_ledRed` (#CC2222), `s_ledGrey` (#888888).
- Used in: DI status cells, DO status cells, toolbar Config Port and Acq status indicators.
- `initLeds()` called once in HomePage constructor.
- Status cells show pixmap + tooltip ("ON"/"OFF"/"UNKNOWN"/"ERROR").

### Toolbar Status Indicators
- `m_ledConfigPort` (QLabel): Green when acquisition running (proxy for health port open), Red otherwise.
- `m_ledAcqStatus` (QLabel): Green when AcquisitionThread::isRunning(), Grey otherwise.
- Updated in `onBtnStartAcqClicked()`, `onBtnStopAcqClicked()`, and `refreshStatusLeds()`.

### ADC Value Processing (Protocol Correction)
ADC values are **NOT** single-bit status indicators. They are 12-bit numerical counts:

```
Raw ADC (0..0x0FFF, 12-bit)
  → Voltage = raw * 2.5 / 4095.0
  → Engineering Unit = evalEuExpression(eu_expression, voltage)
  → Display in Parameter Display Value column
```

- `eu_expression` is read from `config_adc.eu_expression` (stored as `AdcParam::euExpression`).
- Default DB value is `'x'` (voltage = EU, no transformation).
- Expression evaluator: simple recursive descent parser in `dp_app_homepage.cpp` anonymous namespace.
  - Handles: `x`, numeric constants, `+`, `-`, `*`, `/`, parentheses, unary minus.
  - `adcToEu(U16BIT raw, const QString &euExpression)` helper used at all display sites.
- Display format: `QString::number(eu, 'f', 3)` (3 decimal places).
- Raw hex display: REMOVED from Parameter Display column.

### DAC Value Processing
DAC values are 12-bit numerical counts. Analog Outputs dock currently shows fetched raw register
value as hex (unchanged from Part 9). EU conversion not applied to DAC display.

### Health data processing
`onHealthDataReceived(HealthPacket packet)`:
- For each ADC channel i: if `i < packet.adcValues.size()`: raw → EU → display in tblParamDisplay.
- Calls `applyInterlockStates(packet.interlockStatus, packet.bypassStatus)`.
- Calls `applyDinStatus(packet.discreteInStatus)` — uses status_bit from DB.
- Calls `applyDoutStatus(packet.discreteOutStatus)` — uses status_bit from DB.

### populateDocks() — setChannelCounts call
After loading all ADC and DAC params from DB, calls:
```cpp
m_wrapper->setChannelCounts(m_adcParams.size(), m_dacParams.size());
```
This configures the Communication layer for the correct variable-length health frame.

### AcquisitionThread (Phase 2 Protocol Correction)
- Signal: `void sigHealthDataReceived(HealthPacket packet)` — passes full struct.
- HealthPacket registered as Qt metatype in `run()` before first emit:
  `qRegisterMetaType<HealthPacket>("HealthPacket")`
- Interval: 10 ms (constant `POLL_INTERVAL_MS = 10U`).
- Health log: `Reports/<date>/dp_app_health_<hhmmss>.log`, CSV, one line per packet.
- Log format: `hh:mm:ss:zzz;0xBOARD;0xADC0;...;0xADCn;0xDAC0;...;0xDACm;0xINTLK;0xBYPASS;0xDIN;0xDOUT`
- File rotates at 10 MB.

### HealthPacket struct (`common/HealthPacket.h`)
```cpp
struct HealthPacket
{
    U16BIT          boardId;           // Board identifier
    QVector<U16BIT> adcValues;         // Raw 12-bit ADC counts, one per channel (sequence_no order)
    QVector<U16BIT> dacValues;         // Raw 12-bit DAC counts, one per channel (sequence_no order)
    U16BIT          interlockStatus;   // Bitmask: bit (interlock_status_bit-1) = channel active
    U16BIT          bypassStatus;      // Bitmask: bit (bypass_bit-1) = channel bypassed
    U16BIT          discreteInStatus;  // Bitmask: bit (status_bit-1) = DI channel active
    U16BIT          discreteOutStatus; // Bitmask: bit (status_bit-1) = DO channel active
};
Q_DECLARE_METATYPE(HealthPacket)
```

Variable-length health frame format (14 + N_ADC*2 + N_DAC*2 bytes):
- [0-1] A5 A5 header
- [2-3] Board ID (LSB first)
- [4 .. 4+N_ADC*2-1] ADC values, N_ADC channels, LSB first, 12-bit raw
- [4+N_ADC*2 .. +N_DAC*2-1] DAC values, N_DAC channels, LSB first, 12-bit raw
- [+0..+1] Interlock Status, [+2..+3] Bypass Status
- [+4..+5] DIn Status, [+6..+7] DOut Status
- [last 2] 16-bit unsigned sum checksum, LSB first

Checksum covers ALL bytes except the final 2 checksum bytes.
For N_ADC=1, N_DAC=1: 18 bytes (backward-compatible with single-channel hardware).

### Communication layer channel count
`setChannelCounts(nAdc, nDac)` on Communication and ProductWrapper sets `m_impl->m_nAdc` and `m_impl->m_nDac`.
Minimum 1 enforced. Defaults to 1/1. Must be called before AcquisitionThread starts.

### InterlockDialog
Constructor: `(paramName, minimum, maximum, resetAddr, resetBit, bypassAddr, bypassBit, intlkAddr, intlkBit, errAddr, wrapper, username, parent)`
Status GroupBox: Current Status, Error Value, Min Threshold, Max Threshold.
`refreshStatus()` reads interlock + bypass register status.
Developer username bypasses AuthDialog in `requireAuth()`.

### HomeWindow startup
On construction, after creating `m_comm`:
1. Read `board_id` from `settings.ini [General]` — call `m_comm->setBoardId(...)`.
2. Read port framing settings from `[CommPort]` — call `m_comm->configurePort(...)` for both ports.
3. Attempt to open config + health ports from `[CommPort]` port names.
4. setChannelCounts() is called later by HomePage::populateDocks() once the DB is loaded.

### AdcParam struct fields
```cpp
struct AdcParam {
    QString name;
    QString unit;
    QString euExpression; // from config_adc.eu_expression; 'x' = voltage pass-through
    U16BIT  obsAddr;
    U16BIT  errAddr;
    U16BIT  intlkAddr;
    U8BIT   intlkBit;     // 1-indexed; also bit position in interlockStatus bitmask
    U16BIT  bypassAddr;
    U8BIT   bypassBit;    // 1-indexed; also bit position in bypassStatus bitmask
    U16BIT  resetAddr;
    U8BIT   resetBit;
    double  minimum;
    double  maximum;
};
```
