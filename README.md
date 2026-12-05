# ParamountCPP

**A reusable C++ library for managing application settings.**

ParamountCPP is an independent, cross-platform C++ library project. It is designed to integrate into existing CMake-based applications without imposing platform-specific build settings or external dependencies.

## Requirements

- CMake 3.22.1 or newer
- A C++20-compatible compiler
- Ninja (for the provided configure presets)

## Build

Configure and build the project with the preset for your platform.

### Windows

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

## Install

Install the library to the prefix selected by the configure preset:

```sh
cmake --install out/build/<preset-name>
```

The install tree contains the public headers, library artifacts, and CMake package files.

## Use from another CMake project

After installing ParamountCPP, make its installation prefix available through `CMAKE_PREFIX_PATH` or `ParamountCPP_DIR`.

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

## Project status

The repository currently contains the initial library and CMake package structure. The public settings API is under development.

## License

License information will be added before the first public release.
