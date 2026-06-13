# Module Knowledge — Logging Framework

## Files

| File | Purpose |
|---|---|
| `module/logging/dp_wrp_loggingpro.h` | Public API header (pure C++17, no Qt) |
| `module/logging/dp_wrp_logging.cpp` | Implementation (anonymous namespace internal state) |

## Design

Free-function API — no class, no global object. Single global instance via file-scope statics
inside an anonymous namespace.

Two independent log files opened once at startup and kept open:
- **Action log** — user-visible operations, one record per UI action
- **Error log** — developer-facing, one record per failed API call

## Public API

```cpp
S32BIT InitializeLogging(const char *productId, const char *baseDir);
void   ShutdownLogging();
void   LogAction(const char *username, const char *uiModule,
                 const char *action,   const char *status);
void   LogError(const char *module, const char *function, S32BIT returnValue);
```

`InitializeLogging` / `ShutdownLogging` are called once each in `main.cpp` bracketing `app.exec()`.

## Log File Locations

```
<baseDir>/<yyyy-MM-dd>/<productId>_actions_<hhmmss>.log
<baseDir>/<yyyy-MM-dd>/<productId>_error_<hhmmss>.log
```

`baseDir` is passed as `applicationDirPath() + "/Reports"` from `main.cpp` — the module has no
Qt dependency and knows nothing about the application directory.

## Record Formats

Action: `hh:mm:ss:zzz;<username>;<uiModule>;<action>;<status>`  
Error:  `hh:mm:ss:zzz;<module>;<function>;<returnValue>`

Delimiter is `;`. Timestamp is local time including milliseconds.

## Thread Safety

| Symbol | Protection |
|---|---|
| `s_initialized` | `std::atomic<bool>` — lock-free init guard |
| `s_actionFile` + `s_actionCount` | `std::mutex s_actionMutex` |
| `s_errorFile`  + `s_errorCount`  | `std::mutex s_errorMutex` |

Two independent mutexes so action writes never block error writes and vice-versa.

## Flush Strategy

Files are flushed after every `FLUSH_INTERVAL = 10` writes per file, and unconditionally on
`ShutdownLogging()`. Files are never re-opened mid-session.

## Time Implementation

Uses `std::chrono::system_clock::now()` for the wall-clock value and milliseconds.  
`localtime_s` (Windows) / `localtime_r` (POSIX) for thread-safe `std::tm` conversion.
`struct LocalTime` captures all fields; `makeTimestamp()` formats the time portion.

## Integration Points

| Call site | Module | Action / Error logged |
|---|---|---|
| `main.cpp` before `app.exec()` | `InitializeLogging` + `LogAction("system","Application","Startup","SUCCESS")` |
| `main.cpp` after `app.exec()` | `LogAction("system","Application","Shutdown","SUCCESS")` + `ShutdownLogging` |
| `dp_app_loginwindow.cpp` | `LogAction(username,"Authentication","Login","SUCCESS/FAILURE")` |
| `dp_app_homewindow.cpp::closeEvent` | `LogAction(username,"Application","Logout","SUCCESS")` |
| `dp_app_homewindow.cpp::onPageChanged` | `LogAction(username,"Navigation",pageName,"SUCCESS")` |
| `dp_app_adminpage.cpp::onLoadRequested` | `LogAction(username,"Administrator","Load Configuration","SUCCESS/FAILURE")` |
| `dp_app_adminpage.cpp::openDatabase` | `LogError("Database","AdminPage::openDatabase",ERR_FAILURE)` |
| All 4 tab pages — onAddClicked | `LogError` + `LogAction(...,"Add Parameter","SUCCESS/FAILURE")` |
| All 4 tab pages — onDeleteClicked | `LogError` + `LogAction(...,"Delete Parameter","SUCCESS/FAILURE")` |
| All 4 tab pages — onDuplicateClicked | `LogError` + `LogAction(...,"Duplicate Parameter","SUCCESS/FAILURE")` |
| All 4 tab pages — onSaveClicked | `LogError` + `LogAction(...,"Save Configuration","SUCCESS/FAILURE")` |
| `dp_app_configdb.cpp` — open/createTables/saveSummary/upgradeSchema | `LogError` at each `ERR_FAILURE` return |

## Username Propagation Chain

```
HomeWindow(m_username)
  └── AdminPage(m_username, this)
        ├── AdcConfigPage(m_username, this)
        ├── DacConfigPage(m_username, this)
        ├── DiscreteOutPage(m_username, this)
        └── DiscreteInPage(m_username, this)
```

Each class stores `m_username` as `QString`. Before calling `LogAction`, callers do:
```cpp
const std::string un = m_username.toStdString();
LogAction(un.c_str(), ...);
```
The local `std::string` keeps the pointer alive for the duration of the call.

## C++ Standard

`std::filesystem` requires C++17. `CMakeLists.txt` sets `CMAKE_CXX_STANDARD 17`.

## Dependencies

Pure C++17 headers only: `<fstream>`, `<mutex>`, `<atomic>`, `<chrono>`, `<ctime>`,
`<cstdio>`, `<cstring>`, `<string>`, `<filesystem>`.  
No Qt. No platform SDK beyond the C++ standard library (plus `localtime_s` / `localtime_r`
which are covered by the `#ifdef _WIN32` guard).
