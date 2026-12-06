# ParamountCPP Project Status

Last updated: 2026-12-06

## Project Overview

ParamountCPP is an independent, cross-platform C++20 library for managing application settings and runtime configuration.

The API supports statically declared, strongly typed Settings and dynamic access through string identifiers. ParamountCPP manages setting values and their lifecycle without imposing a serialization format, storage backend, UI framework, or application architecture.

Repository: https://github.com/mewnoir/ParamountCPP

## Working Agreements

- Communicate project explanations in Spanish.
- Keep source code, code comments, and documentation in English.
- Prioritize readability, clarity, and professional formatting over compactness. Keep functions, constructors, classes, namespaces, and control-flow blocks structurally formatted. Do not compress function bodies or multiple statements onto one line. Single-statement control-flow blocks may omit braces when clear and supported by the language. Keep short expressions and parameter lists on one line when readable, splitting them only when length or complexity warrants it. Never remove meaningful line breaks or indentation merely to reduce line count.
- Use exact PowerShell commands for local validation.
- Inspect the repository's actual CMake presets and targets before providing build commands. Do not assume that configure presets, build presets, or test presets exist merely because another project defines them.
- Do not modify `master`, merge, squash, delete branches, or create a pull request without explicit user authorization.
- Keep phase work on the active feature branch until the phase is complete.
- Avoid repeating validations that have already passed unless a later change invalidates them.
- Keep disk usage low. Prefer the repository's primary build directory and avoid unnecessary build or install trees.
- Use `snake_case` for source file names and directory names unless an established public naming convention requires otherwise.
- Do not introduce dependencies, public API surface, or architectural complexity without a concrete requirement and prior design consideration.
- Do not make speculative API changes. Explain the problem, trade-offs, and compatibility impact before implementing a design change.
- Update this file when a meaningful task is completed, validation status changes, or the project plan changes.

## Repository and Build Context

- Repository: `mewnoir/ParamountCPP`.
- Local repository: `D:\Projects\CMake\ParamountCPP`.
- Main development platform: Windows, MSVC, Ninja, and CMake.
- C++ standard: C++20.
- Minimum CMake version: 3.22.1.
- The library is designed to be cross-platform and consumable through CMake.
- Active development branch: `setup/library-foundation`.
- Initial foundation commit: `0e28535da3c5e651add4fd45f1608eb0ed52b1cc`.
- The local repository was last confirmed synchronized before the initial API implementation. The user should synchronize only when the implementation delivery is ready for local validation.
- Primary Windows Debug build directory: `out/build/x64-debug`.
- Matching install prefix: `out/install/x64-debug`.
- Avoid additional build/install trees unless a distinct validation requires them.

## Build Configuration

The current `CMakePresets.json` defines both configure presets and build presets.

Available configure and build presets:

- `x64-debug`
- `x64-release`
- `linux-debug`
- `linux-release`
- `macos-debug`
- `macos-release`

The Windows presets use Ninja and `cl.exe`. The base preset places build and install trees under `out/`.

### Windows x64 Debug

Run commands from the repository root:

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
cmake --install out/build/x64-debug
```

The configure preset selects `out/build/x64-debug` and the install prefix `out/install/x64-debug`. The matching build preset exists, so `cmake --build --preset x64-debug` is valid for this repository.

Do not substitute Skaff3D-specific build-directory commands or assume its preset limitations apply here. Conversely, do not assume these commands apply to another repository without inspecting that repository's configuration.

Before running local validation:
1. Confirm the current branch and working tree.
2. Confirm that the local branch tracks the intended remote branch.
3. Inspect the relevant preset and target definitions if they have changed.
4. Run only the validations needed for the current phase.

## Architecture and Design Principles

### Core responsibility

ParamountCPP owns setting definitions, values, lookup, and the setting lifecycle. It should not own application-specific persistence or presentation.

The library should remain independent of:
- JSON, XML, YAML, or any other serialization format.
- A specific filesystem layout or storage backend.
- UI frameworks and application event loops.
- Platform-specific application settings APIs.

### Access models

The intended public API should support both:
- Static, strongly typed setting declarations that can be accessed through C++ variables or objects.
- Dynamic setting lookup and access through string identifiers.

Both access models should use the same Setting state. The agreed direction is a hybrid declaration model with externally owned Setting objects and non-owning Registry associations. See `docs/ARCHITECTURE.md` for the reviewed ownership and lifetime contract.

### Change, apply, and persistence

Keep these concepts separate:

- Modification changes a setting's stored value.
- Application updates the effective runtime state of the consuming application.
- Persistence transfers setting data to or from a storage representation.

Applying settings and saving settings are independent operations. A consumer may apply without saving, or save without applying.

ParamountCPP must not serialize or persist values automatically whenever a setting changes. The consuming application decides when persistence occurs, such as on an explicit Save action, application shutdown, or a consumer-controlled autosave policy.

### Serialization boundary

Do not add a JSON dependency or a built-in serialization format to the core library.

Instead, design consumer-facing access and callback mechanisms that allow an application to enumerate, read, and restore settings using its chosen serialization library or storage system. The Registry now exposes deterministic snapshots and individual entry restoration while leaving serialization and storage consumer-owned. Registry ownership, RAII registration, multiple registries, identifier uniqueness, Registry destruction behavior, and per-Setting hybrid category assignment have been reviewed; see the agreed decisions in `docs/ARCHITECTURE.md`.

### Categories and grouping

The agreed direction is a per-Setting hybrid model:

- A Setting may derive its category path automatically from its identifier.
- A Setting may instead receive an explicit category path independent of its identifier.
- Both modes may coexist in the same Registry.
- The Setting identifier remains its lookup identity; category paths are organizational information.
- Automatic grouping uses the period (`.`) as its hierarchy delimiter. All identifier segments before the final segment form the category path; the final segment identifies the Setting within that path.
- An identifier without a period derives no category path and remains at the Registry root unless explicitly grouped.
- Automatic grouping means changing an identifier may change the derived category path. Explicit grouping avoids that coupling.
- Categories may optionally expose a display name, description, and ordering value. Automatically derived categories require no separate declaration or metadata.

Category metadata is descriptive and does not alter category identity, Setting identifiers, or Setting values. Category definitions and presentation metadata belong to each Registry rather than to Settings, allowing the same Setting to be presented differently by independent Registries.
Malformed identifiers and explicit category paths with empty period-delimited segments are rejected without normalization. Explicit paths use `.` as the hierarchy delimiter; an omitted explicit path represents Registry-root assignment. Category metadata may define an integer `Order`, with ascending order and deterministic path-based tie-breaking. Category enumeration exposes a hierarchical tree with direct Settings, child categories, and separately enumerated root Settings. Explicit empty categories are supported; automatically derived categories exist only while required by registered Settings. The implemented syntax accepts ASCII letters, digits, underscores, and hyphens within non-empty segments. Whitespace and other characters are rejected, and lookup and ordering are case-sensitive.

### Callbacks

Callbacks may be used to notify consumers about setting changes and to integrate application-specific behavior. Their timing, ordering, re-entrancy, lifetime, error handling, and interaction with bulk operations must be considered as part of the API design.

Do not assume that a change callback should also apply or persist a value. Those responsibilities must remain distinct unless a clearly documented API explicitly combines them.

### Agreed ownership and registration direction

- Setting objects are externally owned by the consumer.
- Registries maintain non-owning associations and may observe the same Setting simultaneously.
- Registration is represented by a non-copyable, movable RAII connection.
- The consumer must keep a Setting alive while any of its registrations remain active.
- Each Registry has an independent identifier namespace. Duplicate identifiers and duplicate registration of the same Setting are rejected within that Registry.
- A Registry owns a shared internal control state; Registration objects hold weak references to it.
- Destroying a Registry invalidates its remaining connections. Their later destruction is harmless.
- Registry destruction is cleanup only and does not invoke callbacks, apply values, save data, or destroy Setting objects.

These are agreed architectural directions, not finalized public API signatures.

## Completed Work

### Initial Repository Foundation

- Created the independent `ParamountCPP` repository structure.
- Removed the generated Visual Studio starter application and its Hello CMake executable.
- Added a C++20 library target named `ParamountCPP`.
- Added the build-tree alias `Paramount::ParamountCPP`.
- Added public build and install include interfaces.
- Added CMake package configuration and version files.
- Added installation rules for the library, public headers, and exported CMake targets.
- Added cross-platform Ninja configure presets and matching build presets for Windows, Linux, and macOS.
- Added an initial README.
- Adapted the Skaff3D ignore rules to the files and tools applicable to this repository.
- Confirmed that the root `/out/` build-output directory is already excluded by `.gitignore`.

### Project Documentation

- Added `PROJECT_STATUS.md` to preserve project state, working agreements, validation results, and next steps.
- Added `docs/ARCHITECTURE.md` as the architecture proposal covering responsibilities, access models, lifecycle, callbacks, persistence boundaries, and unresolved design decisions.
- Reviewed and documented the hybrid declaration direction, external Setting ownership, non-owning Registry associations, RAII Registration, multiple Registries, explicit Setting lifetime contract, shared Registry control state, and automatic invalidation on Registry destruction.
- Agreed on per-Setting hybrid category assignment: categories may be derived automatically from identifiers or assigned explicitly, and both modes may coexist within one Registry. The Setting identifier remains independent of its organizational category path.
- Agreed on the period (`.`) as the delimiter for automatic category hierarchy. Identifier segments before the final segment form the category path; an identifier without a period remains at the Registry root unless explicitly grouped.
- Agreed that categories may optionally expose a display name, description, and ordering value. Automatically derived categories require no separate declaration or metadata; category metadata remains descriptive.
- Agreed that category definitions and presentation metadata are Registry-scoped rather than Setting-owned. The same Setting may therefore have different category presentation in different Registries.
- Defined explicit category paths to use the period (`.`) delimiter and the same non-empty-segment structural validation as automatic paths; an omitted explicit path represents Registry-root assignment.
- Defined deterministic category ordering using an optional integer `Order`, ascending numeric order, and ordinal category-path comparison for ties and unordered categories.
- Defined hierarchical category enumeration with direct Setting membership, child categories, separately enumerated Registry-root Settings, and no duplication of Settings into ancestor categories.
- Agreed that explicitly declared empty categories may persist until removed, while automatically derived categories exist only while required by registered Settings; intermediate ancestors are represented as structural nodes.
- The architecture document records agreed architectural decisions separately from unresolved design questions. It is not a finalized public API specification.

### Registry Snapshots and Individual Restoration

- Added `SettingSnapshotEntry` and `RegistrySnapshot` as format-independent value containers.
- Added `Registry::GetSnapshot()`, which copies all registered Setting identifiers and current values in deterministic identifier order.
- Added `Registry::RestoreValue()` for restoring one snapshot entry through the normal Setting mutation path.
- Defined missing-identifier and exact-type mismatch behavior as a `false` return; validator and callback exceptions propagate.
- Documented that snapshots contain values only and do not capture categories, defaults, callbacks, validators, apply state, or saved-value baselines.
- Added tests for deterministic enumeration, restoration across compatible Registries, missing identifiers, type mismatches, validator enforcement, callback behavior, and copy-only value types.
- Updated the installed-package example to capture and restore a snapshot without introducing a serialization dependency.

### Per-Setting Dirty-State Tracking

- Added `Setting<T>::IsModified()` for comparing the current value with its default value when the value type supports equality comparison.
- Added `Setting<T>::IsDirty()` for comparing the current value with its explicitly maintained saved-value baseline.
- Added `Setting<T>::MarkSaved()` to advance the saved-value baseline without changing the current value or invoking callbacks.
- Initialized the saved-value baseline from the Setting's default value.
- Kept default-relative modification and saved-baseline-relative dirtiness independent.
- Kept snapshot capture, snapshot restoration, reset, and apply operations from implicitly advancing the saved baseline.
- Kept `MarkSaved()` available for copy-only and non-equality-comparable value types; equality-based queries are constrained to equality-comparable types.
- Added regression tests covering baseline transitions, reset behavior, independent default/saved comparisons, validator rejection, callback behavior, and copy-only values.
- Added `SettingBase` dirty-state introspection so Registry can query heterogeneous Setting types without assuming equality support.
- Added `Registry::GetDirtyStates()` with deterministic identifier ordering and an optional dirty result for non-equality-comparable types.
- Added `Registry::MarkSaved(identifier)` to advance one registered Setting's baseline without invoking callbacks.
- Deliberately omitted a bulk `MarkAllSaved()` operation because copying arbitrary value types can throw and would make a simple bulk operation partially commit its saved baselines.

### Bulk Snapshot Restoration

- Added `SnapshotRestoreStatus` and `SnapshotRestoreResult` to report bulk restoration outcomes.
- Added `Registry::RestoreSnapshot()` with a preflight pass for missing identifiers, exact type mismatches, and duplicate identifiers.
- Guaranteed that preflight failures do not mutate any Setting.
- Preserved snapshot entry order during the mutation phase.
- Kept normal Setting validation and change callback behavior active during restoration.
- Documented that validator and callback exceptions propagate and may leave earlier entries, or the current callback-throwing Setting, mutated.
- Deliberately omitted rollback and transactional guarantees because callbacks can perform irreversible external operations.
- Added regression tests for successful restoration, structural preflight failures, duplicate entries, validation, callback behavior, callback-driven registration replacement, and callback exceptions.
- Snapshot entries are copied before restoration; registration identities are rechecked before each mutation to prevent callbacks from redirecting later entries to replacement Settings.
- Added `SnapshotRestoreStatus::RegistrationChanged` with partial progress reporting when a callback removes or replaces a pending registration.

### Reentrant Validator and Registry Enumeration Safety

- Copy the active Setting validator before invocation so clearing or replacing the stored validator cannot destroy the callable currently executing.
- Capture Registry registration identities before snapshot value copies and dirty-state comparisons.
- Avoid holding Registry map iterators while invoking user-defined copy constructors or equality operators.
- Recheck registration identity after each user-defined operation and omit entries whose registration was removed or replaced during evaluation.
- Added regression tests for validator self-clearing, snapshot value-copy unregistration, and dirty-state comparison unregistration.
- Documented the behavior and the validator restriction against mutating the Setting value during validation.

### Identifier Exhaustion Safety

- Added a shared monotonic identifier allocator for Registry registrations and Setting callbacks.
- Reserve zero as the exhausted state so identifier wraparound cannot silently reuse an active registration or callback identity.
- Throw `std::overflow_error` when a registration or callback identifier space is exhausted.
- Added regression coverage for the maximum valid identifier and the exhausted state.

### Setting Mutation Exception Safety

- Changed `Setting<T>::Set()` to prepare the previous value, candidate callback value, and callback-list snapshot before assigning the stored value.
- Exceptions during notification preparation now leave the stored value unchanged and do not emit change callbacks.
- Preserved the existing contract that callback exceptions propagate after the value has changed.
- Documented that the exception guarantee of a user-defined value assignment operator remains the responsibility of that value type.
- Added a regression test using a value type whose copy constructor throws during notification preparation.
- Changed the saved-value baseline to replacement storage so `MarkSaved()` can prepare a copy before committing it.
- Added a regression test proving that a failed saved-value copy leaves the previous dirty baseline intact.

### Registry Bulk Application Semantics

- Confirmed that `Registry::ApplyAll()` captures the registrations present at operation start and processes them in deterministic identifier order.
- Confirmed that registrations added during a callback are deferred to a later bulk application, while registrations removed or replaced before their turn are skipped.
- Documented that bulk application is not transactional: completed callback effects remain when a later callback throws, and execution stops without invoking later callbacks or Settings.
- Added a dedicated CTest executable covering partial completion after an apply callback exception and successful subsequent application after removing the failing callback.

### Callable Dispatch Lifetime and Copy Safety

- Store change callbacks, apply callbacks, and validators behind shared ownership.
- Snapshot callback lists by copying shared references rather than copying user-defined callable targets.
- Retain the active validator through shared ownership during validation, so clearing or replacing it cannot destroy the callable currently executing.
- Preserve active callback lifetimes when callbacks are removed or replaced during dispatch.- Add regression coverage proving that normal change dispatch, apply dispatch, and validation do not copy callable targets.
- Verify that Registry Set, Apply, RestoreValue, and RestoreSnapshot finish their current operation after a callback unregisters the Setting, provided the Setting itself remains alive.
- Verify that Registry MarkSaved finishes preparing the saved baseline when a user-defined value copy unregisters the Setting.
- Clarify that a Setting must remain alive not only while Registrations are active, but also until every in-flight Registry operation and callback or validator dispatch using it has completed. Unregistration does not cancel an operation already in progress.

### Current Foundation Commits

- Initial foundation: `0e28535da3c5e651add4fd45f1608eb0ed52b1cc` (`Set up the initial cross-platform library structure`).
- Project status: `deafebd053296310f4ba89dba4c5221c0a5f1340` (`Add persistent project status and working agreements`).
- Architecture proposal: `72ed14793020465e706f07028615e3be6f615c8e` (`Document initial settings architecture`).
- Ownership and registration model: `49e187a76cee7e741576f047e07014304db4762f` (`Document agreed ownership and registration model`).
- Current project status: `4da984cf6bfbed2e7b4746a2609ced2af6dc1279` (`Update project status after ownership design review`).

## Validation Status

- The user confirmed Windows x64 Debug configure and build succeeded.
- The user confirmed both CTest tests passed locally: `ParamountCPPTests` and `ParamountCPPInstallConsumer`.
- The user confirmed installation completed successfully to `out/install/x64-debug`.
- GitHub Actions passed Windows x64 Debug, Linux Debug, and macOS Debug for the expanded behavioral and installed-consumer test suite.
- A follow-up regression test now checks that copy-only value types satisfy the documented copy-constructible/copy-assignable contract through direct mutation, reset, dynamic mutation, and typed Registry reads.
- GitHub Actions passed all six configurations: Windows x64, Linux, and macOS in both Debug and Release, including the installed-package consumer test.
- The user confirmed Windows x64 Debug and Release configure/build succeeded, both CTest tests passed in each configuration, and the Debug install completed successfully.
- The user confirmed the corrected Registry in-flight operation block at commit `4bd2be4` configured and built successfully in Windows x64 Debug and Release, with both existing CTest tests passing in each configuration.
- A dedicated `ParamountCPPRegistryBulkTests` target now covers partial completion and exception propagation in `Registry::ApplyAll()`; this newly added test target is awaiting local validation.

## Initial API Implementation

- Added the public `Setting<T>` type in `include/Paramount/setting.h` with default/current values, typed access, reset, and change callbacks.
- Added `include/Paramount/registry.h` for Registry, Registration, category metadata, and hierarchical enumeration; `paramount.h` is the public umbrella header.
- Added non-owning Registry registration through movable RAII `Registration` objects.
- Added Registry-local identifier uniqueness and support for one Setting registered in multiple Registries.
- Added exact-type dynamic reads and writes through `std::any`.
- Added explicit apply callbacks, per-setting application, and deterministic Registry-wide application.
- Added automatic and explicit category assignment, Registry-scoped category metadata, explicit empty categories, and hierarchical enumeration.
- Added strict ASCII identifier/category validation and case-sensitive lookup.
- Preserved support for copy-only value types while retaining non-throwing move optimizations when the value type supports them.
- Added a dependency-free CTest executable covering typed and dynamic access, callback behavior, Registration lifetime and movement, category metadata isolation, and bulk application semantics.
- Added a standalone installed-package consumer example covering namespace-scope, function-local static accessor, and instance-owned Settings.
- Added optional Setting-owned validation with a shared typed/dynamic enforcement path, explicit rejection messages, and pre-installation validation of current/default values.
- Added regression coverage for accepted/rejected values, Registry mutation, reset, validator installation failures, validator exceptions, and validator removal.
- Documented the validator contract and demonstrated rejected dynamic mutation in the installed-package consumer example.
- Added a CTest integration test that installs the current build, configures the example through `find_package`, builds it, and runs it.
- Added a GitHub Actions build-and-test matrix for Windows, Linux, and macOS Debug configurations.
- The user has confirmed that Windows x64 Debug and Release configure/build succeeded and both CTest tests passed in each configuration. The user also confirmed that Debug installation succeeded. The Setting validation and Registry snapshot/restoration implementations passed local Windows x64 Debug and Release validation. Per-Setting dirty-state tracking passed all six CI configurations; Registry dirty-state enumeration and per-identifier baseline updates also passed all six CI configurations and are awaiting local Windows validation.

## Current Phase and Immediate Next Steps

Current phase: API hardening and consumer validation. The Setting, Registry, Registration, callback, explicit application, dynamic access, category, validation, snapshot restoration, and dirty-state APIs are implemented. Setting mutation prepares notification data before changing the stored value, and saved baselines are committed only after replacement copies succeed. Registration and callback identifiers fail explicitly when their nonzero identifier spaces are exhausted. Registry snapshot, dirty-state enumeration, and typed reads preserve registration identity around user-defined value operations. Change callbacks, apply callbacks, and validators are now stored behind shared ownership: dispatch snapshots copy shared references rather than user-defined callable targets, and an active validator remains alive if it is cleared or replaced during invocation. The Setting lifetime contract now explicitly covers in-flight Registry operations and callback or validator dispatch, not only active Registrations. Regression coverage verifies that dispatch and validation do not copy callable targets. The preceding Registry reentrancy and standalone-header block was validated locally by the user in Windows x64 Debug and Release, with both CTest tests passing in each configuration. The shared callable ownership block was also validated locally by the user in Windows x64 Debug and Release, with both CTest tests passing in each configuration.

Immediate next steps:
1. Complete the consumer-facing API ergonomics review and identify any concrete friction in realistic application usage.
2. Reassess the public API and documentation for 1.0 scope without adding speculative features.
3. Review cross-platform CI coverage and perform a final public-header and installed-consumer audit.

The latest callable ownership block changes private Setting storage for change callbacks, apply callbacks, and validators from directly stored `std::function` objects to shared ownership. Callback dispatch snapshots now copy only shared references, avoiding user-defined callable copy constructors during dispatch preparation. Validator invocation retains the active callable even when it is cleared or replaced reentrantly. The public API signatures remain unchanged. Regression tests track callable copy counts across change dispatch, apply dispatch, and validation. The user validated this block locally in Windows x64 Debug and Release; configure, build, and both CTest tests passed in each configuration. GitHub Actions run `47577254590` failed before any matrix job steps started; all six jobs had no step records or downloadable logs, and rerunning them produced the same pre-step failure. This run provides no compilation or test result.

The subsequent Registry in-flight operation audit added regression coverage for `RestoreValue`, `RestoreSnapshot`, and `MarkSaved` when the current Setting unregisters during its operation. The current operation completes while the Setting remains alive. The first local validation attempt exposed a test declaration-order error: `ReentrantCopyValue` was defined after the test that used it. The type definition has now been moved before that test. The corrected block was validated by the user in Windows x64 Debug and Release: configure and build succeeded, and both CTest tests passed in each configuration.

## Latest API Ergonomics Audit

- Found that the by-value Setting constructors and `Set(T)` prevented copy-only value types with explicitly deleted move constructors from being supplied as temporaries, despite the documented copy-constructible/copy-assignable requirement.
- Replaced the by-value public overloads with const-reference and rvalue-reference overloads. Rvalue paths use `std::move_if_noexcept`, preserving non-throwing move optimizations while copying copy-only or potentially-throwing-move values.
- Added regression coverage for copy-only temporary construction, explicit-category construction, and mutation through a temporary.
- Updated the usage guide to describe the supported copy-only value semantics.
- Replaced the root-only `/out/` ignore rule with `[Oo]ut/`, which also ignores differently-cased and nested output directories.
- Audited the current branch tree: no files under `out/` are tracked at the current base commit. The ignore-rule change therefore prevents future build output from entering Git; it does not need a mass untracking commit.

## Continuity Instructions

At the start of a future ParamountCPP session:

1. Read this file and `docs/ARCHITECTURE.md` from the active development branch.
2. Check the latest commit, current branch, and working-tree state before proposing repository changes.
3. Confirm the current phase, immediate task, and validation status from this file.
4. Review the relevant source and CMake files rather than relying on assumptions from another project.
5. Treat the agreed and implemented decisions in `docs/ARCHITECTURE.md` as the current contract; review proposed changes against concrete use cases.
6. Do not repeat completed work or validations unless new changes make them necessary.
7. Keep the project architecture and API decisions consistent with the principles documented here.
8. Update this file whenever meaningful progress, validation status, or the plan changes.


## Optional JSON Adapter

- Added the optional header-only nlohmann/json adapter in `include/Paramount/adapters/json.h`.
- Kept the core library independent of nlohmann/json. The adapter is disabled by default and exports the separate `Paramount::Json` CMake target when enabled.
- Added a type-indexed codec registry with built-in scalar codecs, default nlohmann conversions for consumer-selected types, and custom encoder/decoder registration.
- Added versioned JSON documents keyed by Setting identifier.
- Added partial restoration: omitted Settings remain unchanged, unknown identifiers are rejected by default, and callers may opt to ignore them.
- Decode all provided values before mutating the Registry. Restoration uses `Registry::RestoreSnapshot()`, preserving Setting validators, change callbacks, exact value types, and the existing non-transactional callback exception contract.
- Added adapter tests for built-in and custom codecs, round trips, partial restoration, unknown identifiers, unsupported document versions, missing codecs, validation, and change callbacks.
- Added a dedicated CI job that fetches nlohmann/json and builds/tests the optional adapter.
- Local compilation and runtime validation of this adapter are pending user verification.

- Follow-up packaging correction: export `Paramount::Json` separately from the core target set, expose its build/install dependencies through generator expressions, and load its export only when the `Json` component is requested. Added an installed-package consumer test for the optional adapter. The consumer must provide an independently discoverable nlohmann/json package.

### JSON Adapter Package Export Correction

- Removed the nlohmann/json target from the installed `Paramount::Json` export interface. CMake cannot export a normal FetchContent target as an external package dependency.
- Kept nlohmann/json as a build-interface dependency for in-tree adapter use.
- Updated `ParamountCPPConfig.cmake` to call `find_dependency(nlohmann_json 3.11 CONFIG)`, load the optional adapter export, and then attach `nlohmann_json::nlohmann_json` to the imported `Paramount::Json` target.
- Documented the separation between build-tree dependency wiring and installed-package dependency wiring.
- The previous packaging correction still failed during CMake generation with FetchContent. This revised correction is committed but awaits local configure, build, and CTest validation.


### JSON Installed-Consumer Dependency Test Fix

- Corrected the installed-consumer test to stop passing nlohmann/json's FetchContent build-tree package directory as an installed package. That build-tree config references a generated targets file that is not available in the current FetchContent layout.
- When the dependency is fetched from source, the test now creates a minimal temporary CMake package configuration that exposes the fetched header directory through the expected imported target. When a real installed package is found, the test continues to use that package.
- This test-harness correction does not change the installed ParamountCPP package contract: downstream users still provide a real nlohmann/json package.
- Local validation exposed a scalar encoding defect: `JsonValue{ value }` selects nlohmann/json's initializer-list constructor and produces a one-element array rather than a scalar.
- Changed the default codec to use direct construction (`JsonValue(value)`) so scalar and container values retain their intended JSON types.
- Corrected the copy-only custom codec test to use direct construction for its integer scalar as well.
- The user's latest Windows x64 Debug run confirmed both the adapter test and installed consumer received arrays instead of scalar values. The correction is committed but awaits local validation.
