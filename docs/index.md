<div class="hero" markdown>

# Settings that stay out of your way

ParamountCPP is a C++20 library built around direct, strongly typed settings members, optional categories, declarative callbacks, and format-independent serialization.

</div>

!!! warning "Development preview"
    The declarative API is under active development and is not ready for production adoption. It supersedes the previous 0.1.0 preview API. No stable release is available.

## The essentials

- **Direct typed access:** use ordinary C++ member names instead of string keys.
- **Optional categories:** declare settings at the root or organize them into nested categories.
- **Declarative callbacks:** connect lambdas, function pointers, and compatible callables.
- **Value management:** validate changes, reset defaults, track modifications, and mark persisted values.
- **Type-aware serialization:** use built-in and user-defined converters through optional adapters.
- **Format independence:** keep the core independent from JSON and other serialization formats.

## Example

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

ApplicationSettings settings;
settings.WindowWidth = 1920;
settings.Window.Width = 1080;
settings.VSync = false;
```

## Documentation

- [Getting Started](getting-started.md)
- [Usage Guide](USAGE.md)
- [Architecture](ARCHITECTURE.md)
- [JSON Adapter](JSON_ADAPTER.md)
- [Changelog](changelog.md)
- [C++ API Reference](api-reference.md)
