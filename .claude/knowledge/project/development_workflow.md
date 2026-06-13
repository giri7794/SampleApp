# Development Workflow

**Authority**: This document is the authoritative reference for all development activity on this project.
It synthesises the rules defined in `.claude/rules/` and the configuration in `.claude/config/project.ini`.
When a rule here conflicts with a rule file, raise the discrepancy before proceeding.

---

## 1. Project Development Philosophy

This project applies a **straight-line, rule-first development model**:

- Rules are written before code.
- Knowledge is maintained in lockstep with code.
- The AI assistant follows the `.claude` framework; the framework does not follow the AI.
- Prefer modifying existing modules over introducing new abstractions.
- Avoid design patterns (MVC, MVP, MVVM, DI frameworks, Service Locators, Repository, Factory)
  unless explicitly requested by the project owner.
- Keep implementations simple, direct, and readable.
- Every file that exists in the codebase must compile cleanly with no warnings under the
  configured toolchain.

---

## 2. Environment Configuration

Authoritative values live in `.claude/config/project.ini`.

| Key               | Value               | Meaning                            |
|-------------------|---------------------|------------------------------------|
| PRODUCT_ID        | dp_app              | File name prefix for UI modules    |
| PRODUCT_NAME      | Desktop Platform    | Human-readable application name    |
| QT_VERSION        | 5.14                | Minimum Qt version required        |
| CPP_STANDARD      | 11                  | Minimum C++ standard required      |
| TARGET_PLATFORMS  | Windows, Linux      | Supported deployment targets       |

All generated code must satisfy these constraints.
If a constraint must be relaxed, update `project.ini` first, then update this document.

---

## 3. Coding Standards

### 3.1 Language and Framework

- Qt Widgets (not Qt Quick / QML).
- Qt 5.14 or higher.
- C++11 or higher.
- MISRA-friendly style (no undefined behaviour, no implicit conversions, no magic numbers).

### 3.2 Type Safety

- Use `enum class` for all enumerations.
- Use `explicit` on all single-argument constructors.
- Use `nullptr` exclusively — never `NULL` or `0` for pointers.
- Use `constexpr` for compile-time constants.
- Apply `const` everywhere it is correct to do so (const correctness).
- No C-style casts; use `static_cast`, `qobject_cast`, or `reinterpret_cast` only when justified.

### 3.3 Structure

- One class per file pair (`.h` + `.cpp`).
- Header files must be self-contained (include everything they need; no reliance on include order).
- Use forward declarations in headers to reduce compile dependencies.
- No magic numbers — all numeric literals are named `constexpr` constants.

### 3.4 Signals and Slots

- Use the new-style `connect()` syntax with function pointers or lambdas.
- Never use `SIGNAL()` / `SLOT()` macros.

### 3.5 Memory Management

- No raw `new` / `delete`.
- Heap-allocated objects owned by a `QObject` parent use Qt parent-child ownership.
- Heap-allocated objects with no `QObject` parent use `std::unique_ptr<T>`.
- `std::shared_ptr<T>` is permitted only when shared ownership is genuinely required.
- Stack allocation is preferred wherever the object lifetime permits.
- No manual `delete` calls anywhere in application code.

### 3.6 Error Handling

- Functions that can fail return a typed result or set an output parameter, not raw `bool`.
- Use Qt's `QIODevice::errorString()` and similar API-specific error accessors.
- Do not throw exceptions across module boundaries.
- Log every error through the project logging facility before returning or propagating.
- Assert preconditions with `Q_ASSERT` (debug) or explicit runtime checks (release).
- Never silently swallow errors.

### 3.7 Threading

- The UI thread (main thread) may only perform UI operations.
- All blocking I/O (serial port, file, network, database) runs on a worker thread.
- Use `QThread` + `QObject::moveToThread()` for worker ownership.
- Do not subclass `QThread` and override `run()` unless a tight event-loop-free loop is required.
- Cross-thread communication uses Qt signals and slots (queued connections are automatic across threads).
- Shared mutable state across threads must be protected by `QMutex` or `QReadWriteLock`.
- No naked `std::thread` — use Qt threading primitives to stay within Qt's event system.

### 3.8 Logging

- Use a single project-wide logging facade (to be defined when the logging module is created).
- Log levels: `Debug`, `Info`, `Warning`, `Critical`.
- `Debug`: developer-only diagnostic information, compiled out in release if required.
- `Info`: normal lifecycle events (start, stop, connect, disconnect).
- `Warning`: recoverable anomalies.
- `Critical`: unrecoverable errors that require operator attention.
- Log messages include: level, timestamp, module name, and message text.
- Do not use `qDebug()` / `qWarning()` directly in application code — route through the logging facade.

---

## 4. Naming Conventions

### 4.1 File Names

| Artefact         | Pattern                             | Example                          |
|------------------|-------------------------------------|----------------------------------|
| Wrapper header   | `dp_wrp_<module>pro.h`             | `dp_wrp_serialportpro.h`         |
| Wrapper source   | `dp_wrp_<module>.cpp`              | `dp_wrp_serialport.cpp`          |
| UI header        | `<product_id>_<module>.h`          | `dp_app_mainwindow.h`            |
| UI source        | `<product_id>_<module>.cpp`        | `dp_app_mainwindow.cpp`          |
| UI form          | `<product_id>_<module>.ui`         | `dp_app_mainwindow.ui`           |
| Knowledge file   | `<module>.md`                       | `serialport.md`                  |

`<module>` is lowercase with no separators (e.g., `serialport`, `mainwindow`, `database`).

### 4.2 Class Names

PascalCase, descriptive noun or noun phrase.

```
MainWindow    SettingsDialog    SerialPort    DatabaseManager
```

### 4.3 Member Variables

`m_` prefix, camelCase.

```cpp
int m_baudRate;
QSerialPort* m_port;
```

### 4.4 Static Variables

`s_` prefix, camelCase.

```cpp
static int s_instanceCount;
```

### 4.5 Global Variables

`g_` prefix, camelCase. Avoid global variables; prefer singleton accessors.

```cpp
int g_applicationFlags;
```

### 4.6 Methods

camelCase, verb or verb phrase.

```cpp
void initializeSystem();
bool connectToDevice();
```

### 4.7 Signals

`sig` prefix, camelCase.

```cpp
void sigDataReceived(const QByteArray &data);
void sigConnectionStateChanged(bool connected);
```

### 4.8 Slots

`on` prefix, camelCase, describing the action or event source.

```cpp
void onConnectClicked();
void onDataReceived(const QByteArray &data);
```

### 4.9 UI Object Names

| Widget type    | Prefix  | Example            |
|----------------|---------|--------------------|
| QPushButton    | `btn`   | `btnConnect`       |
| QLabel         | `lbl`   | `lblStatus`        |
| QComboBox      | `cmb`   | `cmbPort`          |
| QTableView     | `tbl`   | `tblResults`       |
| QLineEdit      | `edt`   | `edtUserName`      |
| QCheckBox      | `chk`   | `chkAutoConnect`   |
| QSpinBox       | `spn`   | `spnBaudRate`      |
| QGroupBox      | `grp`   | `grpConnection`    |
| QProgressBar   | `prg`   | `prgTransfer`      |
| QTextEdit      | `txt`   | `txtLog`           |
| QRadioButton   | `rdo`   | `rdoMode1`         |

Never use auto-generated names such as `pushButton1`, `tableWidget2`, `lineEdit3`.

---

## 5. Wrapper Module Conventions

A wrapper isolates a third-party or system-level dependency behind a Qt-friendly interface.

### 5.1 Files

```
dp_wrp_<module>pro.h    — public interface (signals, slots, types)
dp_wrp_<module>.cpp     — implementation
```

### 5.2 Responsibilities

- Expose only Qt types in the public interface (no raw system types in headers).
- Emit signals for asynchronous events.
- Provide slots for control operations.
- Handle all error states internally and emit an error signal; do not propagate exceptions.
- Run blocking operations on a worker thread managed internally.

### 5.3 Knowledge File

Every wrapper module requires a corresponding knowledge file at:

```
.claude/knowledge/modules/<module>.md
```

The knowledge file documents: purpose, signals, slots, thread model, dependencies.

---

## 6. UI Module Conventions

### 6.1 Files

```
<product_id>_<module>.ui     — Qt Designer form (layout only)
<product_id>_<module>.h      — class declaration
<product_id>_<module>.cpp    — class implementation
```

### 6.2 Responsibilities

- The `.ui` file contains visual layout and widget properties only.
- Business logic is never implemented inside a UI class.
- UI classes connect to wrapper modules or other backend objects via signals and slots.
- UI classes forward user actions to the appropriate backend through slots.
- UI classes update their display in response to signals from backend objects.

### 6.3 Knowledge File

Every UI module requires a corresponding knowledge file at:

```
.claude/knowledge/modules/<module>.md
```

The knowledge file documents: purpose, user interactions, connected backend modules, signals, slots.

---

## 7. Knowledge Maintenance Process

Knowledge files are **part of the source code**. They must be updated whenever code changes.

### 7.1 On Module Creation

1. Generate the module source files.
2. Create the knowledge file in `.claude/knowledge/modules/<module>.md`.
3. If the module introduces new signals or dependencies, update the signal flow document.

### 7.2 On Module Modification

When any module file is changed:

1. Update the module knowledge file.
2. Update signal flow documentation if signals changed.
3. Update thread usage documentation if threading changed.
4. Update dependency list if dependencies changed.

### 7.3 Knowledge File Structure

Each module knowledge file shall contain:

```markdown
# <ModuleName>

## Purpose
One-paragraph description.

## Files
List of source files.

## Public Interface
Signals, slots, and public methods.

## Thread Model
Which thread runs which operations.

## Dependencies
Qt modules and other project modules this module depends on.

## Known Limitations
Any constraints or known issues.
```

---

## 8. Code Generation Process

When generating new code:

1. Confirm module type (wrapper or UI).
2. Derive file names from `project.ini` templates and the naming rules.
3. Generate **complete, compilable files** — never snippets unless explicitly requested.
4. Preserve the existing coding style of the surrounding codebase.
5. Apply all coding standards (const correctness, no magic numbers, new-style connect, etc.).
6. Add Doxygen comments to all public APIs.
7. After generating source files, generate or update the corresponding knowledge file.
8. After generating knowledge, verify signal flow and dependency records are current.

---

## 9. Refactoring Process

1. Identify the specific change and its scope before touching any file.
2. Prefer the smallest change that achieves the goal.
3. Do not introduce new abstractions or patterns during refactoring.
4. Update knowledge files for every modified module.
5. Confirm that the build still compiles cleanly after refactoring.
6. Do not refactor and add features in the same changeset.

---

## 10. Review Process

Before considering any implementation complete:

1. **Naming check** — All file names, class names, variable names, and object names comply with naming rules.
2. **Coding standards check** — No C-style casts, no magic numbers, no SIGNAL/SLOT macros, no raw new/delete.
3. **API documentation check** — All public methods and signals have Doxygen comments.
4. **Thread safety check** — No UI operations off the main thread; no unprotected shared state.
5. **Memory check** — No raw pointers with manual delete; smart pointers or Qt ownership used.
6. **Knowledge check** — Knowledge file is present and current for every touched module.
7. **Build check** — Code compiles with Qt 5.14+ and C++11+ without warnings.

---

## 11. Dependency Management Process

- Qt module dependencies are declared in the `.pro` or `CMakeLists.txt` file.
- Third-party libraries are isolated behind wrapper modules — application code never includes third-party headers directly.
- When adding a new Qt module (e.g., `QSerialPort`), update the build file and document in the relevant knowledge file.
- When adding a system library dependency, create or update the corresponding wrapper module.
- Circular dependencies between modules are not permitted.

---

## 12. Doxygen Documentation Requirements

All public APIs (public methods, signals, Q_PROPERTY) require Doxygen comments.

### 12.1 File Header

```cpp
/*!
 * \file   dp_app_mainwindow.h
 * \brief  Brief one-line description.
 *
 * Longer description if required.
 */
```

### 12.2 Class

```cpp
/*!
 * \class  MainWindow
 * \brief  Brief one-line description.
 *
 * Longer description.
 */
```

### 12.3 Method

```cpp
/*!
 * \brief  Does something specific.
 * \param  portName  The serial port device name.
 * \return True on success, false on failure.
 */
bool connectToPort(const QString &portName);
```

### 12.4 Signal

```cpp
/*!
 * \brief  Emitted when data is received from the device.
 * \param  data  The raw byte data received.
 */
void sigDataReceived(const QByteArray &data);
```

Private methods do not require Doxygen comments but should have brief inline comments where the logic is non-obvious.

---

*Document version: 1.0 — Established at project framework initialisation.*
*Maintained by: AI-assisted development session. Update this file whenever a rule changes.*
