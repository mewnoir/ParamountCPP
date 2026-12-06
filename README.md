# ParamountCPP

<p align="center">
  <strong>A small, typed foundation for application settings in C++.</strong>
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT License"></a>
  <img src="https://img.shields.io/badge/C%2B%2B-20-blue.svg" alt="C++20">
  <img src="https://img.shields.io/badge/CMake-3.22.1%2B-blue.svg" alt="CMake 3.22.1 or newer">
</p>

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

## A Quick Example

```cpp
#include <Paramount/paramount.h>

Paramount::Setting<int> WindowWidth{ "window.width", 1280 };

int main()
{
    Paramount::Registry settings;
    auto registration = settings.Register(WindowWidth);

    WindowWidth.Set(1920);

    const auto width = settings.Get<int>("window.width");
    settings.ApplyAll();
}
```

A `Setting<T>` owns its value and default. A `Registry` provides runtime lookup and grouped operations. The `Registration` keeps the association active for its lifetime and unregisters automatically when it is destroyed.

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
