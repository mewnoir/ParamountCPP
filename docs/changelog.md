# Changelog

All notable changes to ParamountCPP are documented in this file.

## [0.2.0] - Unreleased

The 0.2.0 development line replaces the Registry-centered preview API with a declarative, member-based settings model. This version is not a stable release.

### Added

- Directly accessible, strongly typed settings declared with `PARAMOUNT_SETTING`.
- Optional and nested categories declared with `PARAMOUNT_CATEGORY`.
- Generated metadata for declared settings and categories, without requiring general-purpose reflection.
- Independent values and callback state for each settings object.
- Change callbacks, apply callbacks, validators, reset, modified-state tracking, and saved-state dirty tracking.
- Secondary metadata path lookup for tools and generic integrations.
- An optional nlohmann/json adapter with built-in scalar codecs, named enum mappings, and custom converters.
- Versioned JSON documents that preserve the declared category hierarchy.
- Preflight decoding and validation, duplicate serialization-name detection, and explicit deserialization status reporting.
- CMake package installation with the `Paramount::ParamountCPP` core target and optional `Paramount::Json` target.
- Installed-package consumer tests for the core package and optional JSON adapter.
- Windows, Linux, and macOS CI coverage.
- MkDocs documentation and a generated Doxygen reference for the redesigned public API.

### Changed

- Direct C++ member access is now the primary API; string-based dynamic lookup is secondary.
- The previous Registry, string-identifier, and RAII registration model is no longer part of this API.
- JSON is an optional adapter rather than a required core dependency.
- File I/O remains the application's responsibility; the adapter operates on in-memory JSON values.

## [0.1.0] - Preview, superseded

The 0.1.0 preview exposed a Registry-centered API with string identifiers and explicit registration. It is retained on the original preview history for reference but is superseded by the declarative design in 0.2.0.
