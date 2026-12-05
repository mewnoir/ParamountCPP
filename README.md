# ParamountCPP

**A reusable C++ library for managing application settings.**

ParamountCPP is an independent, cross-platform C++20 library. It integrates into CMake-based applications without imposing platform-specific build settings or external dependencies.

## Requirements

- CMake 3.22.1 or newer
- A C++20-compatible compiler
- Ninja (for the provided configure presets)

## Build

Configure and build the project with the preset for your platform.

### Windows

\`\`\`powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
\`\`\`

### Linux

\`\`\`sh
cmake --preset linux-debug
cmake --build --preset linux-debug
\`\`\`

### macOS

\`\`\`sh
cmake --preset macos-debug
cmake --build --preset macos-debug
\`\`\`

## Run Tests

Tests are enabled by default through CTest:

\`\`\`powershell
ctest --test-dir out/build/x64-debug --output-on-failure
\`\`\`

The suite covers typed and dynamic access, callback behavior, Registration ownership and movement, multiple Registries, category metadata isolation, and bulk application semantics.

It also includes an installed-package integration test. That test installs the current build into a temporary prefix, configures the standalone example with \`find_package(ParamountCPP CONFIG REQUIRED)\`, builds it, and runs it. This validates the package consumers receive rather than only the in-tree target.

## Install

Install the library to the prefix selected by the configure preset:

\`\`\`powershell
cmake --install out/build/x64-debug
\`\`\`

The install tree contains the public headers, library artifacts, and CMake package files.

## Use from Another CMake Project

After installing ParamountCPP, make its installation prefix available through \`CMAKE_PREFIX_PATH\` or \`ParamountCPP_DIR\`.

\`\`\`cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
\`\`\`

A complete consumer example demonstrating namespace-scope Settings, instance-owned Settings, dynamic access, and explicit application is available in [\`examples/basic_usage\`](examples/basic_usage). See [\`docs/USAGE.md\`](docs/USAGE.md) for the ownership contract and API behavior.

## Project Status

The initial Setting, Registry, Registration, callback, dynamic access, explicit application, and category APIs are implemented. The API remains under active validation and is not yet considered stable.

## License

License information will be added before the first public release.
