# Getting Started

## Requirements

- A C++20-compatible compiler
- CMake 3.22.1 or newer
- Ninja when using the repository's configure presets

## Build and install ParamountCPP

From the repository root, configure and build the Windows x64 Debug preset:

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
cmake --install out/build/x64-debug
```

The preset installs to out/install/x64-debug. Use the matching preset for another configuration or platform.

## Add it to a CMake application

Make the install prefix available through CMAKE_PREFIX_PATH, then find and link the package:

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

Include the public header:

```cpp
#include <Paramount/paramount.h>
```

## Create and register a Setting

```cpp
#include <Paramount/paramount.h>

Paramount::Setting<int> WindowWidth{ "window.width", 1280 };

int main()
{
    Paramount::Registry settings;
    auto registration = settings.Register(WindowWidth);

    WindowWidth.Set(1920);

    const auto width = settings.Get<int>("window.width");
}
```

The Setting owns its value and default. The Registry stores a non-owning association, and the Registration object keeps that association active. Keep the Setting alive for as long as its Registration or any operation using it remains active.

## Next steps

- [Usage Guide](USAGE.md) for validation, callbacks, categories, snapshots, and saved-state tracking.
- [JSON Adapter](JSON_ADAPTER.md) for optional serialization support.
- [C++ API Reference](api-reference.md) for the public declarations.
