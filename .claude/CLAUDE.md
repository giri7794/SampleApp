Load configuration from:

.claude/config/project.ini

Load rules:

.claude/rules/naming_rules.md
.claude/rules/coding_rules.md
.claude/rules/ui_rules.md
.claude/rules/generation_rules.md

Follow all loaded rules.

If a configuration value exists in project.ini,
configuration overrides defaults.

Default PRODUCT_ID:

dp_app

All generated code shall:
- Compile with Qt 5.14+
- Compile with C++11+
- Support Windows and Linux
- Follow MISRA-friendly style
- Follow Doxygen documentation rules