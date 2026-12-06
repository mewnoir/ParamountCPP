# ParamountCPP

A lightweight, typed settings and configuration library for C++ applications.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/CMake-3.22.1%2B-064F8C.svg)](https://cmake.org/)
![Platform](https://img.shields.io/badge/Tested-Windows%20x64-lightgrey.svg)

> **Status: 0.1.0 preview.** The library is implemented and its test suite has passed on Windows x64 in Debug and Release configurations. Other platforms have not yet been validated.

ParamountCPP gives application settings a consistent home: typed values, validation, change notifications, runtime lookup, and explicit application. Keep your configuration logic in one place while choosing your own file format and persistence strategy.

The core has no third-party dependencies. An optional JSON adapter is available when you want to use [nlohmann/json](https://github.com/nlohmann/json).

## Getting Started

### Requirements

- A C++20-compatible compiler
- CMake 3.22.1 or newer

### Build and install

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
cmake --install out/build/x64-debug
```

### Connect your application

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

Make the installation prefix available through `CMAKE_PREFIX_PATH` or `ParamountCPP_DIR`.

## Use Settings in Your Application

The example below declares two settings, registers them, connects change and apply callbacks, updates their values, and applies the configuration:

```cpp
#include <Paramount/paramount.h>

#include <iostream>

int main()
{
    int appliedWindowWidth = 1280;
    bool appliedVSync = true;

    Paramount::Setting<int> windowWidth{
        "window.width",
        1280
    };

    Paramount::Setting<bool> vSync{
        "graphics.vsync",
        true
    };

    Paramount::Registry settings;

    auto widthRegistration = settings.Register(windowWidth);
    auto vSyncRegistration = settings.Register(vSync);

    windowWidth.AddOnChanged(
        [](const int& previous, const int& current)
        {
            std::cout << "Window width changed from "
                      << previous << " to " << current << '\\n';
        }
    );

    windowWidth.AddOnApply(
        [&appliedWindowWidth](const int& value)
        {
            appliedWindowWidth = value;
        }
    );

    vSync.AddOnApply(
        [&appliedVSync](const bool& value)
        {
            appliedVSync = value;
        }
    );

    windowWidth.Set(1920);
    vSync.Set(false);

    const auto width = settings.Get<int>("window.width");
    if (!width || *width != 1920)
        return 1;

    settings.ApplyAll();

    if (appliedWindowWidth != 1920 || appliedVSync)
        return 2;

    return 0;
}
```

`AddOnChanged` runs immediately after a setting's stored value changes. `AddOnApply` runs only when the application explicitly calls `Apply()` or `Registry::ApplyAll()`. This lets an application distinguish between editing a configuration value and applying it to the actual system.

A `Setting<T>` owns its value, default, and callbacks. A `Registry` provides runtime lookup and bulk operations. Each `Register()` call returns a move-only RAII object; keep it alive while the setting should remain registered. The setting itself must outlive its registration.

## What You Get

- **Typed settings** with defaults, reset, validation, and change notifications.
- **Runtime access** through identifiers, with exact type checking.
- **Explicit application** through per-setting or Registry-wide callbacks.
- **Independent registries** for separate application contexts or profiles.
- **Snapshots and state tracking** for consumer-managed persistence.
- **Optional JSON support** without adding a serialization dependency to the core.

## Optional JSON Adapter

Enable the adapter when configuring ParamountCPP:

```powershell
cmake --preset x64-debug -DPARAMOUNTCPP_BUILD_JSON_ADAPTER=ON -DPARAMOUNTCPP_FETCH_JSON_DEPENDENCY=ON
cmake --build --preset x64-debug
```

Then link `Paramount::Json` and include `<Paramount/adapters/json.h>`. Applications that only use the core do not need nlohmann/json.

## Documentation

- [Getting Started](docs/getting-started.md)
- [Usage Guide](docs/USAGE.md)
- [JSON Adapter](docs/JSON_ADAPTER.md)
- [Architecture](docs/ARCHITECTURE.md)
- [Changelog](CHANGELOG.md)

The documentation website and generated [C++ API reference](https://mewnoir.github.io/ParamountCPP/api/) are being prepared.

## Compatibility

ParamountCPP targets C++20 and uses CMake package exports for integration. Windows x64 Debug and Release have passed the full local test suite. Linux and macOS presets are provided but have not yet been validated.

## License

ParamountCPP is available under the [MIT License](LICENSE). The license is also installed with the package under `share/licenses/ParamountCPP`.
