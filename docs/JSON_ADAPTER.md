# JSON Adapter

The previous preview JSON adapter serialized a Registry keyed by string identifiers. That implementation has been removed from the declarative redesign because it does not match the new settings metadata tree.

The replacement adapter is being designed around:

- Nested JSON objects that follow declared categories.
- Root-level settings stored directly in the document root.
- Built-in converters for booleans, integral types, floating-point types, and strings.
- Explicit enum name mappings, with numeric enum encoding available only when requested.
- User-defined converters for application-specific types.
- Document versioning and explicit handling of unknown or invalid values.

The adapter will remain optional and will use [nlohmann/json](https://github.com/nlohmann/json). The core library will not include JSON headers or depend on JSON types.

The adapter is not available in this development revision yet. Do not use the old preview examples or package options; they refer to the superseded Registry API.
