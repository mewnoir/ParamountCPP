# ParamountCPP

<div class="hero" markdown>

# Settings that stay out of your way

ParamountCPP is a lightweight C++20 library for declaring typed application settings, validating changes, and coordinating runtime access without dictating how your application stores or presents configuration.

[Get started](getting-started.md){ .md-button .md-button--primary }
[Explore the API](api-reference.md){ .md-button }

</div>

---

## A focused foundation for application configuration

<div class="grid cards" markdown>

- **Typed settings**

  Declare values with their C++ type, default, and optional validation rules.

- **Runtime access**

  Register settings and find or update them by stable identifiers through a Registry.

- **Explicit behavior**

  Separate value-change notifications from applying values to the running application.

- **Persistence freedom**

  Capture and restore format-independent snapshots. Choose your own storage format.

- **Optional JSON support**

  Add the nlohmann/json adapter only when your application needs it.

- **No required third-party dependencies**

  Keep the core small and independent of UI frameworks, filesystems, and serialization libraries.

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

A Setting owns its value and callbacks. A Registry provides non-owning runtime access, while the RAII Registration controls how long that Setting remains registered.

## Where to go next

<div class="grid cards" markdown>

- **Getting Started**

  Install ParamountCPP and link it to a CMake application.

  [Read the guide](getting-started.md)

- **Usage Guide**

  Learn about registration, callbacks, validation, snapshots, and saved-state tracking.

  [Explore usage](USAGE.md)

- **JSON Adapter**

  Serialize and restore settings with the optional nlohmann/json integration.

  [Read about JSON](JSON_ADAPTER.md)

- **C++ API Reference**

  Browse the generated reference for the public headers.

  [Open API reference](api-reference.md)

</div>

## Project status

ParamountCPP **0.1.0 preview** is validated on Windows x64 with MSVC in Debug and Release configurations. Linux and macOS have not yet been validated.

The initial API is a preview and is not yet promised to be stable for a 1.0 release.
