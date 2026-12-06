# ParamountCPP Project Status

Last updated: 2026-12-06

## Project Overview

ParamountCPP is an independent C++20 library for application settings and runtime configuration.

The library provides strongly typed Setting declarations, runtime Registry lookup, validation, change and apply callbacks, category organization, snapshots, saved-state tracking, and an optional JSON adapter. The core remains independent of serialization libraries and application-specific persistence.

Repository: https://github.com/mewnoir/ParamountCPP

## Working Agreements

- Communicate project explanations in Spanish.
- Keep source code, code comments, and documentation in English.
- Prioritize readability, clarity, and professional formatting.
- Use exact PowerShell commands for local validation.
- Inspect the repository's actual CMake presets and targets before providing build commands.
- Keep release integration deliberate. Use a temporary branch, make coherent development commits, then integrate through Squash and Merge so master receives one consolidated commit for each completed work phase.
- Keep master as the permanent branch and remove temporary branches after successful integration.
- Do not create tags or publish releases without the user's explicit approval.
- Avoid repeating validations that have already passed unless a later change invalidates them.
- Keep disk usage low and use the repository's existing out/ build directories.
- Use snake_case for source file names and directory names unless an established public naming convention requires otherwise.
- Do not introduce dependencies, public API surface, or architectural complexity without a concrete requirement and prior design consideration.
- Update this file when meaningful work, validation status, or release plans change.

## Repository State

- Repository: mewnoir/ParamountCPP.
- Permanent branch: master.
- Current integrated master commit: e2f1a4efdf120cc44675a3884a3b09e7c929ac1e.
- Current preparation branch: release/0.1.0-preparation.
- Pull request: https://github.com/mewnoir/ParamountCPP/pull/5.
- All release preparation changes remain outside master until reviewed and approved.
- C++ standard: C++20.
- Minimum CMake version: 3.22.1.
- Main validation platform: Windows x64, MSVC, Ninja, and CMake.
- Build output is stored under out/, which is ignored by Git.

## Architecture and Public Contract

The architecture, ownership, lifetime, callback, category, Registry, and exception-safety decisions are documented in docs/ARCHITECTURE.md. Consumer-facing behavior and examples are documented in docs/USAGE.md.

The established design includes:

- Hybrid static and instance-owned Setting declarations.
- Externally owned Setting objects and non-owning Registry associations.
- Movable RAII Registration objects.
- Multiple independent Registries with Registry-local identifier namespaces.
- An explicit Setting lifetime contract, including in-flight operations.
- Shared Registry control state and safe invalidation of registrations when a Registry is destroyed.
- Typed and exact-type dynamic access.
- Setting-owned validation and separate change/apply callbacks.
- Automatic or explicit hierarchical categories with Registry-scoped metadata.
- Deterministic snapshots, individual restoration, preflight-checked bulk restoration, and documented non-transactional mutation behavior.
- Independent default-relative modified state and saved-baseline dirty state.
- An optional JSON adapter that is separate from the dependency-free core.

The initial API is a preview and is not promised to be a stable 1.0 interface. Future API expansion must be justified by concrete consumer needs and explicit design review.

## Implemented Components

- Public headers under include/Paramount/.
- Core CMake target: Paramount::ParamountCPP.
- Optional JSON target: Paramount::Json.
- Optional JSON adapter header: <Paramount/adapters/json.h>.
- Core installed-package consumer example: examples/basic_usage.
- CMake package configuration and exported targets.
- Installed MIT license at share/licenses/ParamountCPP/LICENSE.
- Configure, build, and test presets for Windows x64, Linux, and macOS.
- CTest coverage for the core API, Registry bulk operations, JSON adapter, and installed-package consumers.

## Documentation

The consumer-facing documentation uses a customized MkDocs Material site. The light scheme uses neutral white and graphite surfaces; the dark scheme uses a restrained slate and charcoal palette. Navigation points to the existing usage, JSON adapter, and architecture guides. The landing page introduces the library, a concise complete usage example, and clear guide entry points.

Doxygen is configured through Doxyfile to generate an HTML reference from the public headers under include/Paramount/. The generated API reference is placed under the api/ path in the published site.

The public headers now include Doxygen documentation for SettingBase, Setting<T>, Registry, Registration, snapshot and category data types, CodecRegistry, and the JSON serialization/deserialization API. The comments describe public behavior, parameters, return values, validation, callback timing, registration lifetime, snapshot restoration guarantees, JSON format handling, and relevant exception behavior. The generated reference still requires local validation and visual review. The PowerShell build script and GitHub Pages workflow stage Doxygen's HTML under docs/api before MkDocs runs, allowing the generated API link to be checked while keeping strict link validation enabled. The local script removes this temporary staging directory after the site is built.

The documentation dependencies are isolated in requirements-docs.txt. The documentation build and GitHub Pages deployment workflow is .github/workflows/docs.yml. It builds on pushes to the preparation branch and master; deployment is restricted to master.

The first documentation workflow run (run 47673652313) failed before any job step started. GitHub assigned no runner (runner_id=0), matching the earlier account-level Actions runner restriction. This is not a Doxygen, MkDocs, or source-build failure. If that restriction still applies, the site can be built and published through an alternative method. GitHub Pages may also require its repository setting to use GitHub Actions as the deployment source.

Doxygen is free and open-source software. It is used only to generate the API reference and is not a runtime or build dependency of ParamountCPP consumers.

## Optional JSON Adapter

The adapter is disabled by default and controlled by:

- PARAMOUNTCPP_BUILD_JSON_ADAPTER
- PARAMOUNTCPP_FETCH_JSON_DEPENDENCY

Both options default to OFF. The adapter uses nlohmann/json and exports Paramount::Json when enabled. Consumers requesting the installed Json component must independently provide a compatible nlohmann/json CMake package; fetching the dependency while building ParamountCPP does not bundle it for downstream consumers.

The JSON document is versioned and stores values by Setting identifier. The adapter supports built-in scalar codecs and custom codecs, partial restoration, configurable handling of unknown identifiers, and decoding all entries before Registry mutation. It does not perform file I/O, apply values, or mark values as saved.

## Validation Status

The user confirmed the following results on 2026-12-06 for the current integrated master source:

| Configuration | Build | CTest |
|---|---|---|
| Windows x64 Debug | Passed | 5/5 passed |
| Windows x64 Release | Passed | 5/5 passed |

The five tests cover core Setting and Registry behavior, Registry bulk application, JSON adapter behavior, the installed JSON-component consumer, and the installed core-package consumer including the MIT license.

The JSON scalar encoding correction was also validated: scalar values serialize as JSON scalars rather than one-element arrays.

The new Doxygen comments have not yet been validated by a local documentation build. The build process now stages the generated Doxygen HTML inside the MkDocs source tree before building, so the API link can be validated without disabling strict link checking. Re-run the complete documentation script after pulling the latest preparation branch.

Linux and macOS have not been validated. The previous CI workflow was removed after repository runners could not start jobs. The new documentation workflow is separate from test CI and must not be presented as a source compilation or test result.

## Release Preparation: 0.1.0

The intended first version is v0.1.0, an initial preview matching the CMake project version. The user approved the MIT License and confirmed the public copyright attribution:

Copyright (c) 2026 Mew Noir

The license is present at the repository root and installed with the package.

Remaining release-preparation objectives:

1. Build and review the generated Doxygen reference, including its class and member documentation.
2. Review the README, Getting Started, Usage Guide, JSON Adapter Guide, architecture notes, and CMake package contract as a consistent public experience.
3. Run final Windows x64 Debug and Release configure, build, and full CTest validation after all changes.
4. Integrate the completed preparation branch into master through Squash and Merge and verify the resulting master commit.
5. Present the final release candidate for review.

Do not create the v0.1.0 tag or publish a GitHub Release until the user explicitly authorizes publication. Linux and macOS validation remains documented as future work and is not a prerequisite for this initial Windows-validated preview.

## Continuity Instructions

At the start of a future ParamountCPP session:

1. Read this file and the relevant sections of docs/ARCHITECTURE.md.
2. Check the latest commit, current branch, and working-tree state before proposing repository changes.
3. Confirm the current phase, immediate task, and validation status from this file.
4. Review relevant source and CMake files rather than relying on assumptions.
5. Treat the documented architecture and implemented contracts as authoritative; review proposed changes against concrete use cases.
6. Do not repeat completed work or validations unless new changes make them necessary.
7. Preserve the temporary-branch, Squash and Merge, and post-merge branch-cleanup policy.
