# ParamountCPP

A lightweight C++20 library for declaring strongly typed application settings.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/CMake-3.22.1%2B-064F8C.svg)](https://cmake.org/)

> **Development status:** The declarative API is under active development and is not ready for adoption. The previous 0.1.0 preview API is being superseded. No stable release is available.

ParamountCPP is designed around direct C++ member access, optional categories, declarative callbacks, and format-independent serialization.

## Intended API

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

int main()
{
    ApplicationSettings settings;

    settings.WindowWidth = 1920;
    settings.Window.Width.Set(1920);
    settings.VSync = false;
}
```

Settings are ordinary typed members. Categories are optional, and root settings can coexist with nested categories.

## Design goals

- Direct typed access without mandatory string identifiers.
- Independent settings instances with their own values.
- Inline callbacks using native C++ lambdas or existing functions.
- Built-in support for arithmetic types, strings, and enums.
- Extensible converters for user-defined types.
- Optional serialization adapters, independent from the core.
- No mandatory third-party dependencies.

## Development

The redesign is being developed on the `redesign/declarative-settings-api` branch. The existing `master` branch is preserved as the previous preview reference until the replacement is validated.

See [the architecture](docs/ARCHITECTURE.md) and [usage guide](docs/USAGE.md) for the current design. Both describe an evolving API and are not a stability commitment.

## License

ParamountCPP is available under the [MIT License](LICENSE).
