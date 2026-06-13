# Coding Rules

Target:
- Qt Widgets
- Qt 5.14+
- C++11+

Standards:
- MISRA-friendly
- const correctness
- enum class
- explicit constructors
- nullptr only

Avoid:
- C-style casts
- magic numbers
- SIGNAL/SLOT macros
- raw new/delete

Use:
- constexpr
- std::unique_ptr
- forward declarations

One class per file pair.

Header files must be self-contained.

All public APIs require Doxygen comments.