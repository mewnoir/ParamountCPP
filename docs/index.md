<div class="hero" markdown>

# Settings that stay out of your way

ParamountCPP is a lightweight C++20 library for declaring typed application settings, validating changes, and coordinating runtime access without dictating how your application stores or presents configuration.

[Get started](getting-started.md){ .md-button .md-button--primary }
[Explore the API](api-reference.md){ .md-button }

</div>

---

## The essentials

<div class="grid cards" markdown>

- **Typed settings**

  Declare values with their C++ type, default, and optional validation rules.

- **Runtime access**

  Register settings and find or update them by identifier through a Registry.

- **Explicit application**

  Keep changing a value separate from applying it to the running application.

- **Persistence freedom**

  Capture and restore snapshots using the storage format your application already uses.

- **Optional JSON**

  Add the nlohmann/json adapter only when you need it.

- **No required third-party dependencies**

  The core stays independent of UI frameworks, filesystems, and serialization libraries.

</div>

## A small example

```cpp
#include <Paramount/paramount.h>

Paramount::Setting<int> WindowWidth{ "window.width", 1280 };

int main()
{
    Paramount::Registry settings;
    auto registration = settings.Register(WindowWidth);

    WindowWidth.AddOnChanged(
        [](const int& previous, const int& current)
        {
            // React to a stored value change.
        }
    );

    WindowWidth.AddOnApply(
        [](const int& width)
        {
            // Apply the value to the application.
        }
    );

    WindowWidth.Set(1920);
    settings.ApplyAll();
}
```

A Setting owns its value and callbacks. A Registry provides non-owning runtime access; the RAII Registration controls how long the Setting remains registered.

## Choose a guide

<div class="grid cards" markdown>

- **Getting Started**

  Build, install, and link ParamountCPP to a CMake application.

  [Read the guide](getting-started.md)

- **Usage Guide**

  Work with validation, callbacks, snapshots, and saved-state tracking.

  [Explore usage](USAGE.md)

- **JSON Adapter**

  Serialize and restore settings with the optional nlohmann/json integration.

  [Read about JSON](JSON_ADAPTER.md)

- **C++ API Reference**

  Browse the generated reference for public classes and functions.

  [Open the reference](api-reference.md)

</div>

## Project status

ParamountCPP **0.1.0 preview** has been validated on Windows x64 with MSVC in Debug and Release configurations. Linux and macOS have not yet been validated.
