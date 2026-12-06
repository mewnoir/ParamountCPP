# ParamountCPP

**Typed application settings and runtime configuration for C++20.**

ParamountCPP provides a compact foundation for declaring settings, validating values, reacting to changes, and accessing configuration at runtime. The core stays independent of serialization and storage choices.

## Explore the documentation

### [Getting Started](getting-started.md)

Install the library and connect it to a CMake application.

### [Usage Guide](USAGE.md)

Learn about Settings, Registries, callbacks, categories, snapshots, and saved state.

### [JSON Adapter](JSON_ADAPTER.md)

Add optional JSON serialization through nlohmann/json.

### [C++ API Reference](api-reference.md)

Browse the generated reference for the public headers.

## Design at a glance

- **Typed values:** use Setting<T> with a default value and optional validation.
- **Runtime registry:** find and update settings through stable identifiers.
- **Explicit application:** choose when callbacks apply values to your application.
- **Consumer-owned persistence:** capture snapshots and use the format or storage system you prefer.
- **Optional integrations:** keep third-party serialization dependencies out of the core.

ParamountCPP is currently in its **0.1.0 preview**. Its public API is implemented and validated on Windows x64 in Debug and Release configurations. Linux and macOS builds have not yet been validated.
