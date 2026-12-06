# ParamountCPP

**A reusable C++20 library for application settings and runtime configuration.**

ParamountCPP provides strongly typed settings, runtime lookup, validation, change tracking, explicit application callbacks, and format-independent snapshots. It is designed for CMake-based applications and keeps application-specific persistence and presentation under consumer control.

The core library has no third-party runtime dependency. An optional JSON adapter integrates with [nlohmann/json](https://github.com/nlohmann/json) without adding that dependency to core consumers.

## Features

- Strongly typed `Setting<T>` values with defaults and reset support.
- Static and instance-owned Setting declarations backed by the same runtime state.
- Multiple independent Registries with non-owning, movable RAII registrations.
- Exact-type dynamic reads and writes through string identifiers.
- Setting-owned validators shared by typed and dynamic mutation.
- Separate change and apply callbacks.
- Explicit per-setting and Registry-wide application.
- Automatic or explicit hierarchical categories with Registry-scoped metadata.
- Format-independent Registry snapshots and preflight-checked bulk restoration.
- Independent modified and saved-state tracking.
- Optional, versioned JSON serialization with built-in and custom codecs.

## Requirements

- CMake 3.22.1 or newer
- A C++20-compatible compiler
- Ninja for the provided configure presets

## Build

Configure and build with the preset for your platform.

### Windows x64

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
```

### Linux

```sh
cmake --preset linux-debug
cmake --build --preset linux-debug
```

### macOS

```sh
cmake --preset macos-debug
cmake --build --preset macos-debug
```

## Run Tests

Run the test preset for the configuration you built:

```powershell
ctest --preset x64-debug --output-on-failure
```

For the optional JSON adapter, enable it explicitly when configuring:

```powershell
cmake --preset x64-debug -DPARAMOUNTCPP_BUILD_JSON_ADAPTER=ON -DPARAMOUNTCPP_FETCH_JSON_DEPENDENCY=ON
cmake --build --preset x64-debug
ctest --preset x64-debug --output-on-failure
```

The test suite covers typed and dynamic access, validators, callback and Registration lifetimes, category behavior, snapshots, restoration, dirty-state tracking, bulk application, JSON codecs, and installed-package consumers.

## Install

Install the build to the prefix selected by the configure preset:

```powershell
cmake --install out/build/x64-debug
```

The installation contains public headers, library artifacts, CMake package files, and the project license.

## Use from Another CMake Project

After installation, make the installation prefix available through `CMAKE_PREFIX_PATH` or `ParamountCPP_DIR`.

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

A complete consumer example is available in [`examples/basic_usage`](examples/basic_usage). It demonstrates namespace-scope, function-local static accessor, and instance-owned Settings, dynamic access, validation, snapshots, restoration, and explicit application.

See the [Usage Guide](docs/USAGE.md) for the API contract and ownership requirements.

## Optional JSON Adapter

The adapter is disabled by default. Enable it with `PARAMOUNTCPP_BUILD_JSON_ADAPTER=ON` and link the exported `Paramount::Json` target:

```cmake
find_package(ParamountCPP CONFIG REQUIRED COMPONENTS Json)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::Json
)
```

Consumers requesting the `Json` component must independently provide a compatible nlohmann/json CMake package. See the [JSON Adapter Guide](docs/JSON_ADAPTER.md) for dependency setup, codecs, document format, and restoration behavior.

## Project Status

The current release target is **0.1.0**, an initial preview. The core API and optional JSON adapter are implemented. Windows x64 Debug and Release configurations have passed the complete local test suite. Linux and macOS have not yet been validated.

GitHub Actions workflows are temporarily absent from the repository. Their removal reflects the current runner availability constraint; it does not indicate a source or test failure. Cross-platform validation remains future work.

## License

ParamountCPP is distributed under the [MIT License](LICENSE). The license is included in the repository and installed packages under `share/licenses/ParamountCPP`.
