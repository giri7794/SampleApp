# Framework Review

**Date**: 2026-06-13
**Reviewer**: AI-assisted framework audit
**Scope**: `.claude/` directory — configuration, rules, templates, knowledge structure, naming consistency, Qt Widgets readiness.

---

## Executive Summary

The project has a well-intentioned rule framework in place. Four rule files and a configuration file are present. However, the framework has several gaps that will cause ambiguity during development: a naming inconsistency between `CLAUDE.md` and the actual rule files, missing rule coverage for threading, error handling, logging, and memory management, the complete absence of a templates directory, and no knowledge base structure beyond what has just been created. All findings are documented below with recommended actions.

---

## 1. Missing Configuration Items

### 1.1 Build System Type *(Missing)*

`project.ini` does not specify whether the project uses `qmake` (`.pro` file) or `CMake` (`CMakeLists.txt`).
This causes ambiguity when generating the project file or adding Qt module dependencies.

**Recommended addition to `project.ini`**:
```ini
[BUILD]
BUILD_SYSTEM=qmake
PROJECT_FILE=ModulatorApp.pro
```

### 1.2 Application Version *(Missing)*

No version string is defined. Version is commonly needed in `About` dialogs, log headers, and installer metadata.

**Recommended addition**:
```ini
[PRODUCT]
VERSION_MAJOR=1
VERSION_MINOR=0
VERSION_PATCH=0
```

### 1.3 Debug and Release Configuration *(Missing)*

No configuration distinguishes debug from release behaviour (e.g., log level, assert behaviour).

**Recommended addition**:
```ini
[BUILD]
DEFAULT_BUILD=Debug
RELEASE_LOG_LEVEL=Warning
DEBUG_LOG_LEVEL=Debug
```

### 1.4 Log Output Target *(Missing)*

No configuration specifies where log output is directed (console, file, or both).

**Recommended addition**:
```ini
[LOGGING]
LOG_TARGET=Console,File
LOG_FILE=logs/app.log
```

### 1.5 Thread Pool Size *(Missing)*

If the application uses multiple worker threads, no configuration governs how many are permitted.

**Recommended addition** (if applicable):
```ini
[THREADING]
MAX_WORKER_THREADS=4
```

---

## 2. Missing Rules

### 2.1 Threading Rules *(Missing dedicated rule file)*

Threading behaviour is mentioned in `coding_rule.md` only implicitly (no raw `new/delete`).
No dedicated rule file defines:
- Which thread owns which object.
- How to perform `moveToThread()`.
- Queue connection requirements.
- Mutex usage policy.

**Recommended action**: Create `.claude/rules/threading_rule.md`.

### 2.2 Error Handling Rules *(Missing dedicated rule file)*

No rule file defines how errors are reported, propagated, or logged.
Current rules only prohibit raw `new/delete`; they do not address:
- Return value vs exception policy.
- Error signal conventions.
- Q_ASSERT vs runtime checks.

**Recommended action**: Create `.claude/rules/error_handling_rule.md`.

### 2.3 Logging Rules *(Missing dedicated rule file)*

No rule file defines:
- The logging facade to use.
- Prohibited direct use of `qDebug()` in application code.
- Log level semantics.
- Log message format.

**Recommended action**: Create `.claude/rules/logging_rule.md`.

### 2.4 Memory Management Rules *(Partial — embedded in coding_rule.md)*

`coding_rule.md` prohibits raw `new/delete` and specifies `std::unique_ptr`, but does not address:
- When to use Qt parent-child ownership vs smart pointers.
- `QPointer` usage for weak references to `QObject`.
- Avoiding `QSharedPointer` in tight loops.

**Recommended action**: Expand `coding_rule.md` with a dedicated Memory Management section, or create `.claude/rules/memory_rule.md`.

### 2.5 Testing Rules *(Missing)*

No rule file defines:
- Whether unit tests are required.
- Which framework to use (`QTestLib`, `Google Test`, or none).
- Test file naming conventions.
- What constitutes a sufficient test.

**Recommended action**: Create `.claude/rules/testing_rule.md` once the testing strategy is decided.

### 2.6 Build System Rules *(Missing)*

No rule file defines:
- How to add Qt modules to the build file.
- Whether `SUBDIRS` or a flat project structure is used.
- Warning flags that must be enabled.

**Recommended action**: Create `.claude/rules/build_rule.md`.

---

## 3. Missing Templates

The `.claude/` directory contains no `templates/` subdirectory.
Templates are essential for consistent AI-assisted code generation.

### 3.1 Wrapper Module Template *(Missing)*

No template exists for:
- `dp_wrp_<module>pro.h`
- `dp_wrp_<module>.cpp`

**Recommended action**: Create:
```
.claude/templates/wrapper/dp_wrp_templatepro.h
.claude/templates/wrapper/dp_wrp_template.cpp
```

### 3.2 UI Module Template *(Missing)*

No template exists for:
- `<product_id>_<module>.h`
- `<product_id>_<module>.cpp`
- `<product_id>_<module>.ui`

**Recommended action**: Create:
```
.claude/templates/ui/dp_app_template.h
.claude/templates/ui/dp_app_template.cpp
.claude/templates/ui/dp_app_template.ui
```

### 3.3 Knowledge File Template *(Missing)*

No template exists for module knowledge files.

**Recommended action**: Create:
```
.claude/templates/knowledge/module_template.md
```

### 3.4 Main Window Template *(Missing)*

The application entry point (`main.cpp`, `MainWindow`) has no canonical template.

**Recommended action**: Create when the first UI module is generated.

---

## 4. Missing Knowledge Files

### 4.1 Knowledge Directory *(Newly created)*

The `.claude/knowledge/` directory did not exist before this review session.
The following structure is now established:

```
.claude/knowledge/
    project/
        development_workflow.md    ← created this session
        framework_review.md        ← this file
    modules/                       ← to be populated as modules are created
```

### 4.2 Signal Flow Document *(Missing)*

No document tracks the overall signal flow between modules as the system grows.

**Recommended action**: Create `.claude/knowledge/project/signal_flow.md` when the first two modules are connected.

### 4.3 Thread Architecture Document *(Missing)*

No document describes which threads exist at runtime and which objects live on each thread.

**Recommended action**: Create `.claude/knowledge/project/thread_architecture.md` when the first worker thread is introduced.

### 4.4 Module Dependency Map *(Missing)*

No document tracks inter-module dependencies.

**Recommended action**: Create `.claude/knowledge/project/dependency_map.md` as modules are added.

---

## 5. Naming Inconsistencies

### 5.1 Rule File Names — Singular vs Plural *(Critical)*

`CLAUDE.md` instructs the AI to load:
```
.claude/rules/naming_rules.md
.claude/rules/coding_rules.md
.claude/rules/ui_rules.md
.claude/rules/generation_rules.md
```

The actual files on disk are:
```
.claude/rules/naming_rule.md
.claude/rules/coding_rule.md
.claude/rules/ui_rule.md
.claude/rules/generation_rule.md
```

The `s` discrepancy means the load directives in `CLAUDE.md` reference files that do not exist.
The AI assistant loads the context directly and applies the rules regardless, but the inconsistency will cause confusion in automated tooling and with new contributors.

**Recommended action**: Standardise on the singular form (current on-disk names).
Update `CLAUDE.md` to reference:
```
.claude/rules/naming_rule.md
.claude/rules/coding_rule.md
.claude/rules/ui_rule.md
.claude/rules/generation_rule.md
```

### 5.2 Wrapper Header Suffix — `pro.h` Convention *(Notable)*

The wrapper header suffix `pro.h` (e.g., `dp_wrp_serialportpro.h`) is an unconventional Qt pattern.
Standard Qt practice uses `_p.h` for private headers.
`pro.h` is not self-explanatory to contributors unfamiliar with the project.

**Recommended action**: Document the meaning of `pro.h` in the naming rules and in this framework.
If `pro` stands for "public interface" or "protocol", make this explicit.
No change is required if the convention is intentional and documented.

### 5.3 Knowledge File Location *(Newly established — no inconsistency yet)*

Knowledge files are defined in `generation_rule.md` without specifying a path.
This review establishes `.claude/knowledge/modules/<module>.md` as the canonical path.
Ensure `generation_rule.md` is updated to reference this path explicitly.

---

## 6. Suggested Improvements

### 6.1 Update `CLAUDE.md` Rule References

Fix the singular/plural inconsistency in the `Load rules:` section (see §5.1).

### 6.2 Add Knowledge Path to `generation_rule.md`

The generation rule says "Generate corresponding knowledge file" but gives no path.
Add:
```
Knowledge files are stored at:
.claude/knowledge/modules/<module>.md
```

### 6.3 Create `templates/` Directory

Implement templates for wrapper, UI, and knowledge files so generation is consistent and
does not rely entirely on the AI's interpretation of rules (see §3).

### 6.4 Create Dedicated Rule Files

Create the following rule files (see §2):
- `.claude/rules/threading_rule.md`
- `.claude/rules/error_handling_rule.md`
- `.claude/rules/logging_rule.md`
- `.claude/rules/build_rule.md`

### 6.5 Expand `project.ini`

Add the missing configuration sections for build system, versioning, logging, and threading (see §1).

### 6.6 Define the `pro.h` Meaning Explicitly

Add a one-line explanation to `naming_rule.md` clarifying what `pro` represents in `dp_wrp_<module>pro.h`.

### 6.7 Add Widget Object Name Table to `ui_rule.md`

The current `ui_rule.md` lists five example object names.
A complete prefix table for all common Qt Widgets types will eliminate ambiguity.
The full table is now defined in `development_workflow.md §4.9`.
Mirror it in `ui_rule.md`.

---

## 7. Recommended Project Startup Tasks

Complete these tasks before writing any application code.

| Priority | Task | File(s) |
|----------|------|---------|
| 1 — Critical | Fix CLAUDE.md rule file references (singular form) | `.claude/CLAUDE.md` |
| 2 — Critical | Decide and document build system (qmake or CMake) | `.claude/config/project.ini`, `.claude/rules/build_rule.md` |
| 3 — High | Create wrapper module template | `.claude/templates/wrapper/` |
| 4 — High | Create UI module template | `.claude/templates/ui/` |
| 5 — High | Create knowledge file template | `.claude/templates/knowledge/module_template.md` |
| 6 — High | Create threading rule file | `.claude/rules/threading_rule.md` |
| 7 — High | Create error handling rule file | `.claude/rules/error_handling_rule.md` |
| 8 — High | Create logging rule file | `.claude/rules/logging_rule.md` |
| 9 — Medium | Expand `project.ini` with version, build, log sections | `.claude/config/project.ini` |
| 10 — Medium | Update `generation_rule.md` with knowledge file path | `.claude/rules/generation_rule.md` |
| 11 — Medium | Document `pro.h` meaning in naming rule | `.claude/rules/naming_rule.md` |
| 12 — Medium | Add full widget prefix table to `ui_rule.md` | `.claude/rules/ui_rule.md` |
| 13 — Low | Create build rule file | `.claude/rules/build_rule.md` |
| 14 — Low | Create testing rule file (once strategy is decided) | `.claude/rules/testing_rule.md` |

---

## 8. Qt Widgets Development Readiness Assessment

| Area | Status | Notes |
|------|--------|-------|
| Qt version requirement | Ready | 5.14+ defined in `project.ini` |
| C++ standard | Ready | C++11+ defined in `project.ini` |
| Platform targets | Ready | Windows and Linux defined |
| Naming conventions | Ready | Defined in `naming_rule.md` |
| UI file conventions | Ready | Defined in `ui_rule.md` |
| Coding standards | Ready | Defined in `coding_rule.md` |
| Signal/slot style | Ready | New-style required by `coding_rule.md` |
| Memory management | Partial | No dedicated rule; covered in `development_workflow.md` |
| Threading model | Partial | Not formally ruled; covered in `development_workflow.md` |
| Error handling | Partial | Not formally ruled; covered in `development_workflow.md` |
| Logging | Not ready | No logging module or rule defined |
| Build system | Not ready | Not specified in configuration |
| Templates | Not ready | No templates directory exists |
| Knowledge structure | Ready | Established this session |
| Doxygen requirements | Ready | Stated in `CLAUDE.md` and `coding_rule.md` |

**Overall readiness**: The framework is sufficient to begin generating the first module, provided
Priority 1 and Priority 2 tasks are completed first.

---

*Framework review version: 1.0 — Performed at project framework initialisation.*
*Next review: after first module is generated, or when rules are modified.*
