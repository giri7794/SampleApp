# Generation Rules

Generate complete compilable files.

Never generate snippets unless requested.

Preserve existing coding style.

Do not introduce:

- MVC
- MVP
- MVVM
- Dependency Injection Frameworks
- Service Locators
- Repository Pattern
- Factory Pattern

unless explicitly requested.

Keep implementations straightforward.

Prefer modifying existing modules over creating new abstractions.

When generating a wrapper:

Generate:

dp_wrp_<module>pro.h
dp_wrp_<module>.cpp

When generating a UI:

Generate:

<product_id>_<module>.ui
<product_id>_<module>.h
<product_id>_<module>.cpp

Whenever a module is created:

1. Generate corresponding knowledge file.

Whenever a module is modified:

1. Update module knowledge.
2. Update signal flow if required.
3. Update thread usage if required.
4. Update dependencies if required.

Knowledge files are considered part of the source code.

Code and knowledge must remain synchronized.