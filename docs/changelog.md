# Changelog

All notable changes to ParamountCPP are documented in this file.

## [0.1.0] - Unreleased

This is the initial preview release of ParamountCPP.

### Added

- Strongly typed C++20 Setting<T> declarations with defaults, reset, validation, and change notifications.
- Runtime Registry lookup and exact-type dynamic access.
- Movable RAII registrations with non-owning Setting associations and support for multiple independent Registries.
- Explicit per-Setting and Registry-wide apply callbacks.
- Automatic and explicit hierarchical categories with Registry-scoped metadata.
- Format-independent Registry snapshots, individual restoration, and preflight-checked bulk restoration.
- Independent modified-state and saved-baseline dirty-state tracking.
- Optional nlohmann/json integration through the Paramount::Json CMake target.
- Built-in scalar JSON codecs and registration of custom codecs.
- CMake package installation with exported core and optional JSON targets.
- Installation of the MIT license alongside the package.
- Windows, Linux, and macOS CMake configure, build, and test presets.
- Core, Registry, JSON adapter, and installed-package consumer tests.
- Usage, architecture, and JSON adapter documentation.
- A MkDocs Material documentation site and generated Doxygen API reference.
