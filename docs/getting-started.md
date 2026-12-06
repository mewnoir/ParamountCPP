# Getting Started

## Requirements

- A C++20-compatible compiler
- CMake 3.22.1 or newer
- Ninja when using the repository's configure presets

## Build and install

Run these commands from the repository root:

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
cmake --install out/build/x64-debug
```

The preset installs ParamountCPP to `out/install/x64-debug`.

## Use it from CMake

Add the installation prefix to `CMAKE_PREFIX_PATH`, then find and link the package:

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

Include the public header in your source:

```cpp
#include <Paramount/paramount.h>
```

## Declare and register a setting

```cpp
#include <Paramount/paramount.h>

Paramount::Setting<int> WindowWidth{
    "window.width",
    1280
};

int main()
{
    Paramount::Registry settings;
    auto registration = settings.Register(WindowWidth);

    WindowWidth.Set(1920);

    const auto width = settings.Get<int>("window.width");
    if (!width || *width != 1920)
        return 1;

    return 0;
}
```

The Setting owns its value. The Registry keeps a non-owning association, controlled by the returned RAII registration. Keep the registration alive while the Setting should be available through the Registry, and keep the Setting alive for the entire registration lifetime.

## Next

- [Usage Guide](USAGE.md) for validation, callbacks, snapshots, and saved-state tracking.
- [JSON Adapter](JSON_ADAPTER.md) for optional serialization support.
- [C++ API Reference](api-reference.md) for public classes and functions.
