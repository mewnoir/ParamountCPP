# Getting Started

!!! warning "Development preview"
    The declarative API is under active development and is not ready for production adoption. It supersedes the previous 0.1.0 preview API. No stable release is available.

## Requirements

- A C++20-compatible compiler
- CMake 3.22.1 or newer

## Build and test from source

Configure, build, and run the core test suite with CMake:

```powershell
cmake -S . -B out/build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build out/build --config Debug
ctest --test-dir out/build -C Debug --output-on-failure
```

Install the library to a local prefix when you want to consume it from another CMake project:

```powershell
cmake --install out/build --config Debug --prefix out/install
```

The optional JSON adapter is disabled by default. To build and install it, install nlohmann/json first and configure with `-DPARAMOUNTCPP_BUILD_JSON_ADAPTER=ON`. See the [JSON Adapter guide](JSON_ADAPTER.md) for its dependency and package component.

## Declare settings

Include the public header and derive an application-owned type from `Paramount::Settings`:

```cpp
#include <Paramount/paramount.h>

class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, WindowWidth, 1280);
    PARAMOUNT_SETTING(bool, VSync, true);

    PARAMOUNT_CATEGORY(Window,
    {
        PARAMOUNT_SETTING(int, Width, 1280);
        PARAMOUNT_SETTING(int, Height, 720);
    });
};
```

Use ordinary member access:

```cpp
ApplicationSettings settings;

settings.WindowWidth.Set(1920);
settings.Window.Width = 1920;
settings.VSync = false;
```

Settings are declared as members of the application-owned type. Root-level settings and nested categories can coexist; categories are optional.

For callbacks, validation, metadata, and the current implementation contract, see the [Usage Guide](USAGE.md).

## Consume the installed CMake package

The installed package exports the `Paramount::ParamountCPP` target. In the consuming project's `CMakeLists.txt`:

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

add_executable(MyApplication main.cpp)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

Configure the consuming project with the installation prefix:

```powershell
cmake -S . -B build -DCMAKE_PREFIX_PATH="path/to/ParamountCPP/out/install"
cmake --build build --config Debug
```

Replace the prefix with the actual installation directory. The package is not published as a stable release yet, so source installation is currently the supported way to try the redesigned API.

## Next steps

- [Usage Guide](USAGE.md): callbacks, validators, metadata, and value state.
- [JSON Adapter](JSON_ADAPTER.md): optional JSON serialization and custom converters.
- [C++ API Reference](api-reference.md): generated public-header reference.
