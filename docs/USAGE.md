# Using ParamountCPP

This guide demonstrates namespace-scope Settings, instance-owned Settings, dynamic access, callbacks, and the lifetime relationship between Settings, Registries, and Registrations.

## Define Settings

Settings can be declared at namespace scope when they represent application-wide configuration:

```cpp
namespace ApplicationSettings
{
    inline Paramount::Setting<int> WindowWidth{
        "window.width",
        1280
    };

    inline Paramount::Setting<bool> VSync{
        "graphics.vsync",
        true
    };
}
```

For settings that should be initialized on first use, use a function-local static accessor:

```cpp
namespace ApplicationSettings
{
    Paramount::Setting<int>& GetAutosaveInterval()
    {
        static Paramount::Setting<int> setting{
            "application.autosave_interval",
            300
        };

        return setting;
    }
}
```

Since C++11, initialization of a function-local static is thread-safe. This avoids depending on cross-translation-unit dynamic initialization order. The returned reference remains valid until program shutdown.

They can also be members of an application-owned object:

```cpp
class UserPreferences
{
public:
    Paramount::Setting<std::string> ProfileName{
        "profile.name",
        "Default"
    };
};
```

A Setting owns its value, default value, and callbacks. The application owns the Setting object itself.

Choose the declaration pattern according to ownership and initialization needs:

- Use an `inline` namespace-scope Setting for simple application-wide settings declared in a header.
- Use a function-local static accessor when lazy initialization or cross-translation-unit initialization order matters.
- Use an instance member when each application, profile, session, or component instance needs independent state.

Avoid making a global Registry depend on global Setting initialization. Prefer constructing the Registry in an application-owned object or in `main`, then registering Settings explicitly. Do not use a Setting constructor to access other global objects whose initialization order may be unspecified.

A Setting's lifetime must also cover every active Registration. Static storage duration often makes this straightforward, but it does not make destruction-order dependencies safe automatically. In particular, avoid callbacks that capture shorter-lived objects by reference unless those callbacks are removed before the captured objects are destroyed.

## Register Settings

A Registry provides dynamic lookup and bulk operations. Registering a Setting returns a move-only RAII object:

```cpp
UserPreferences preferences;
Paramount::Registry registry;

auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);
auto profileRegistration = registry.Register(preferences.ProfileName);
```

The Setting must outlive every active Registration that refers to it. Declare the Setting before its Registry and declare Registration objects after the Registry when they are local variables. C++ destroys local variables in reverse declaration order, so the registrations are released before the Registry and Settings.

A Setting may be registered with multiple Registries. Each Registry has its own identifier namespace and category metadata, while all Registries observe the same Setting value and callbacks.

## Typed and Dynamic Access

Typed code accesses the Setting directly:

```cpp
ApplicationSettings::WindowWidth.Set(1920);
const int width = ApplicationSettings::WindowWidth.Get();
```

Dynamic code uses the Registry and an exact runtime type:

```cpp
registry.Set("window.width", std::any{ 2560 });

const auto width = registry.Get<int>("window.width");
if (width)
{
    // Use the retrieved value.
}
```

Dynamic reads return an empty `std::optional` when the identifier is missing or the requested type does not match. Dynamic writes return `false` when the identifier is missing or the supplied `std::any` contains a different type. No implicit type conversion is performed.

`Registry::Set` reports whether the identifier and value type were accepted. It returns `true` even when an equality-comparable Setting already contains the supplied value and no change notification is emitted.

## Validate Values

A Setting may own an optional validator. The validator returns `std::nullopt` to accept a value or an error message to reject it:

```cpp
ApplicationSettings::WindowWidth.SetValidator(
    [](const int& width) -> std::optional<std::string>
    {
        if (width < 640 || width > 7680)
            return "Window width must be between 640 and 7680.";

        return std::nullopt;
    }
);
```

Validation is shared by typed and dynamic access because it belongs to the Setting itself. It runs before equality checks, mutation, and change callbacks. A rejected value throws `std::invalid_argument`; the current value remains unchanged and no change callback runs. Exceptions thrown by the validator propagate unchanged.

Installing a validator also checks the Setting's current and default values. If either is rejected, the validator is not installed. `ClearValidator()` removes the rule. Reset uses the same validation path as Set, so a default value accepted during installation is normally valid for reset.

The validator is called synchronously and should be deterministic for the same input. It should not modify the Setting it validates or rely on unsynchronized mutable state. The consumer remains responsible for any external state captured by the validator.

A validation rejection is distinct from a missing identifier or runtime type mismatch. `Registry::Set` returns `false` for the latter cases, but propagates validation exceptions.

## Change and Apply Callbacks

Change callbacks run synchronously after a value changes:

```cpp
ApplicationSettings::WindowWidth.AddOnChanged(
    [](const int& previous, const int& current)
    {
        // React to the stored value changing.
    }
);
```

Apply callbacks are separate. They run only when the application explicitly applies a Setting:

```cpp
ApplicationSettings::WindowWidth.AddOnApply(
    [](const int& width)
    {
        // Update the application's effective window size.
    }
);

registry.Apply("window.width");
registry.ApplyAll();
```

Callback lists are snapshotted before invocation. Adding or removing callbacks during an invocation affects later invocations, not the active snapshot. Re-entrant Setting modifications are permitted. Callback exceptions propagate to the caller; they do not roll back a value that has already changed.

## Persistence Boundary

ParamountCPP does not read or write configuration files. A consumer can enumerate identifiers with `Registry::GetSettingIdentifiers`, retrieve values through typed or dynamic access, and serialize them using its chosen format and storage system.

Restoring a value should use the normal Setting or Registry mutation path so that type checking and change callbacks remain consistent. Applying and persisting values remain explicit, independent consumer operations.

## Build the Installed-Package Example

The repository contains a complete example in `examples/basic_usage`. It is also built and executed by the `ParamountCPPInstallConsumer` CTest test, which installs the current build into a temporary prefix and configures the example through `find_package(ParamountCPP CONFIG REQUIRED)`.

To build it manually after installing ParamountCPP:

```powershell
cmake -S examples/basic_usage -B out/example-build -DCMAKE_PREFIX_PATH="$PWD/out/install/x64-debug"
cmake --build out/example-build
ctest --test-dir out/example-build --output-on-failure
```
