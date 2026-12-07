# ParamountCPP

A lightweight C++20 library for declaring strongly typed application settings.

[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](https://en.cppreference.com/w/cpp/20)
[![CMake](https://img.shields.io/badge/CMake-3.22.1%2B-064F8C.svg)](https://cmake.org/)

> **Development status:** The declarative API is under active development and is not ready for production adoption. It supersedes the previous 0.1.0 preview API. No stable release is available.

ParamountCPP is built around direct C++ member access, optional categories, declarative callbacks, and format-independent serialization.

## API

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

Settings are ordinary typed members. Categories are optional, and root-level settings can coexist with nested categories. No string identifiers are required for normal declaration or access.

## Design goals

- Direct, strongly typed member access.
- Independent values and callback state for each settings instance.
- Inline callbacks using native C++ lambdas, function pointers, and compatible callables.
- Validation, reset, modified-state tracking, and saved-state dirty tracking.
- Generated metadata for generic tools and serialization adapters.
- Optional serialization adapters independent from the core.
- No mandatory third-party dependencies.

## Documentation

- [Getting Started](docs/getting-started.md)
- [Usage Guide](docs/USAGE.md)
- [Architecture](docs/ARCHITECTURE.md)
- [JSON Adapter](docs/JSON_ADAPTER.md)
- [Changelog](docs/changelog.md)
- [C++ API Reference](https://mewnoir.github.io/ParamountCPP/api/)

The public API and documentation are still evolving. See the [development branch](https://github.com/mewnoir/ParamountCPP/tree/redesign/declarative-settings-api) for the current implementation.

## License

ParamountCPP is available under the [MIT License](LICENSE).
