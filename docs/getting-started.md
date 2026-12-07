# Getting Started

!!! warning "Development preview"
    The declarative API is under active development and is not ready for adoption. The previous 0.1.0 preview API is being superseded.

## Requirements

- A C++20-compatible compiler
- CMake 3.22.1 or newer

## Build

Configure and build the project with CMake:

```powershell
cmake -S . -B out/build -DCMAKE_BUILD_TYPE=Debug
cmake --build out/build
ctest --test-dir out/build --output-on-failure
```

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

For callbacks, validation, metadata, and current implementation limitations, see the [Usage Guide](USAGE.md).

## CMake integration

The installed package exports the `Paramount::ParamountCPP` target:

```cmake
find_package(ParamountCPP CONFIG REQUIRED)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::ParamountCPP
)
```

The package integration will be validated as part of the redesign. No stable package release is available yet.
