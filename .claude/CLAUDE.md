Load configuration from:

.claude/config/project.ini

Load rules:

.claude/rules/naming_rules.md
.claude/rules/coding_rules.md
.claude/rules/ui_rules.md
.claude/rules/generation_rules.md
.claude/rules/testing_rules.md
.claude/rules/documentation_rules.md

Load templates:

.claude/templates/*

Follow all loaded rules.

If a configuration value exists in project.ini,
configuration overrides defaults.

Default PRODUCT_ID:

dp_app

Before starting any task:

1. Read project.ini
2. Load all rule files
3. Load all applicable templates
4. Identify impacted modules
5. Verify destination folders
6. Check architecture constraints
7. Check requirement traceability

If required information is missing,
stop and request clarification.

All generated code shall:

* Compile with Qt 5.14+
* Compile with C++11+
* Support Windows and Linux
* Follow MISRA-friendly style
* Follow Doxygen documentation rules
