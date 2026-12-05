# ParamountCPP Project Status

Last updated: 2026-12-05

## Project Overview

ParamountCPP is an independent, cross-platform C++20 library for managing application settings and runtime configuration.

The intended API will support both statically declared, strongly typed settings and dynamic access through string identifiers. ParamountCPP should manage setting values and their lifecycle without imposing a serialization format, storage backend, UI framework, or application architecture.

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
- The local repository has not yet been confirmed synchronized with the active development branch.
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

The relationship between these access models, registration, ownership, type safety, and duplicate identifiers must be designed explicitly before implementation.

### Change, apply, and persistence

Keep these concepts separate:

- Modification changes a setting's stored value.
- Application updates the effective runtime state of the consuming application.
- Persistence transfers setting data to or from a storage representation.

Applying settings and saving settings are independent operations. A consumer may apply without saving, or save without applying.

ParamountCPP must not serialize or persist values automatically whenever a setting changes. The consuming application decides when persistence occurs, such as on an explicit Save action, application shutdown, or a consumer-controlled autosave policy.

### Serialization boundary

Do not add a JSON dependency or a built-in serialization format to the core library.

Instead, design consumer-facing access and callback mechanisms that allow an application to enumerate, read, and restore settings using its chosen serialization library or storage system. The exact API and callback contracts remain to be designed.

### Callbacks

Callbacks may be used to notify consumers about setting changes and to integrate application-specific behavior. Their timing, ordering, re-entrancy, lifetime, error handling, and interaction with bulk operations must be considered as part of the API design.

Do not assume that a change callback should also apply or persist a value. Those responsibilities must remain distinct unless a clearly documented API explicitly combines them.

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

### Current Foundation Commit

- Branch: `setup/library-foundation`.
- Commit: `0e28535da3c5e651add4fd45f1608eb0ed52b1cc`.
- Commit message: `Set up the initial cross-platform library structure`.

## Validation Status

- The repository structure and CMake files have been inspected through GitHub.
- The configure and build preset definitions have been inspected.
- No local configure, build, install, or external-consumer validation has been confirmed yet.
- Do not report the project as locally built or validated until the user supplies the corresponding command output.

## Current Phase and Immediate Next Steps

Current phase: initial library foundation and project setup.

1. Synchronize the local repository with `setup/library-foundation` and verify the branch and working tree.
2. Review this project status document and adjust its working agreements or roadmap with the user.
3. Configure and build the library using the commands documented above.
4. Install the library and verify the resulting package layout.
5. Create a small external CMake consumer to validate `find_package(ParamountCPP CONFIG REQUIRED)` and `Paramount::ParamountCPP`.
6. Design the public settings API before implementing substantial functionality.
7. Add focused automated tests alongside the API implementation.
8. Keep documentation and examples aligned with the actual public API and supported behavior.

Do not begin the full settings implementation before the public API responsibilities and lifecycle contracts have been discussed.

## Continuity Instructions

At the start of a future ParamountCPP session:

1. Read this file from the active development branch.
2. Check the latest commit, current branch, and working-tree state before proposing repository changes.
3. Confirm the current phase, immediate task, and validation status from this file.
4. Review the relevant source and CMake files rather than relying on assumptions from another project.
5. Do not repeat completed work or validations unless new changes make them necessary.
6. Keep the project architecture and API decisions consistent with the principles documented here.
7. Update this file whenever meaningful progress or a plan change needs to be preserved.
