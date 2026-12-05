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

## Basic usage

```cpp
#include <Paramount/paramount.h>

#include <string>

namespace ApplicationSettings
{
    inline Paramount::Setting<int> WindowWidth{
        "graphics.window_width",
        1280
    };

    inline Paramount::Setting<bool> VSync{
        "graphics.vsync",
        true
    };
}

int main()
{
    Paramount::Registry registry;

    auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
    auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);

    ApplicationSettings::WindowWidth.Set(1920);

    const auto width = registry.Get<int>("graphics.window_width");
    registry.ApplyAll();

    return width && *width == 1920 ? 0 : 1;
}
```

Settings can also be members of application-owned objects. The consumer must keep each Setting alive until all of its Registration objects have been destroyed.

Dynamic access uses exact runtime type matching:

```cpp
registry.Set("graphics.window_width", std::any{ 2560 });
const auto width = registry.Get<int>("graphics.window_width");
```

Change callbacks run when a value changes. Application callbacks are separate and run only through `Setting::Apply`, `Registry::Apply`, or `Registry::ApplyAll`. ParamountCPP does not persist values automatically and does not depend on a serialization format.

## Tests

Tests are enabled by default through CTest:

```sh
cmake --preset x64-debug
cmake --build --preset x64-debug
ctest --test-dir out/build/x64-debug --output-on-failure
```

Use the matching build directory for Linux and macOS presets.

## Project status

The initial typed and dynamic settings API, Registry lifecycle, callbacks, explicit application, and category enumeration are implemented. The API is under active validation and is not yet considered stable.

## License

License information will be added before the first public release.
