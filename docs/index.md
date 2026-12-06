# ParamountCPP

**Typed application settings and runtime configuration for C++20.**

ParamountCPP provides a compact foundation for declaring settings, validating values, reacting to changes, and accessing configuration at runtime. The core stays independent of serialization and storage choices.

<div class="grid cards" markdown>

-   :material-rocket-launch: **Getting Started**

    ---

    Install the library and connect it to a CMake application.

    [:octicons-arrow-right-24: Get started](getting-started.md)

-   :material-book-open-variant: **Usage Guide**

    ---

    Learn about Settings, Registries, callbacks, snapshots, and saved state.

    [:octicons-arrow-right-24: Read the guide](USAGE.md)

-   :material-code-json: **JSON Adapter**

    ---

    Add optional JSON serialization through nlohmann/json.

    [:octicons-arrow-right-24: Explore JSON support](JSON_ADAPTER.md)

-   :material-api: **C++ API Reference**

    ---

    Browse the generated reference for the public headers.

    [:octicons-arrow-right-24: Open API reference](api-reference.md)

</div>

## Design at a glance

- **Typed values:** use Setting<T> with a default value and optional validation.
- **Runtime registry:** find and update settings through stable identifiers.
- **Explicit application:** choose when callbacks apply values to your application.
- **Consumer-owned persistence:** capture snapshots and use the format or storage system you prefer.
- **Optional integrations:** keep third-party serialization dependencies out of the core.

ParamountCPP is currently in its **0.1.0 preview**. Its public API is implemented and validated on Windows x64 in Debug and Release configurations. Linux and macOS builds have not yet been validated.
