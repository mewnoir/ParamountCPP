# Using ParamountCPP

This guide covers the common operations needed to use settings in an application. The [C++ API reference](api-reference.md) documents every public type and function.

## Declare settings

Use a namespace-scope setting for application-wide values:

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

Use a member setting when each object needs independent values:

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

Both forms use the same Setting API. The application owns each Setting object.

## Register settings

A Registry provides lookup and bulk operations. Keep each returned registration alive for as long as the Setting should be available through that Registry:

```cpp
UserPreferences preferences;
Paramount::Registry registry;

auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);
auto profileRegistration = registry.Register(preferences.ProfileName);
```

A Registry does not own registered Settings. Each Setting must outlive its registration and any Registry operation currently using it. A Setting can be registered with more than one independent Registry.

## Read and update values

Use the Setting directly when the identifier is known at compile time:

```cpp
ApplicationSettings::WindowWidth.Set(1920);
const int width = ApplicationSettings::WindowWidth.Get();
```

Use the Registry when the identifier is only known at runtime:

```cpp
const auto width = registry.Get<int>("window.width");
if (width)
{
    // Use the retrieved value.
}

const bool updated = registry.Set(
    "window.width",
    std::any{ 2560 }
);
```

A typed Registry read returns an empty `std::optional` when the identifier is missing or the requested type does not match. Dynamic writes require an exact type match; ParamountCPP does not convert values implicitly.

## Validate values

Attach a validator to reject values that do not meet application rules:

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

Return `std::nullopt` to accept a value or an error message to reject it. A rejected value throws `std::invalid_argument` and leaves the stored value unchanged.

Validation belongs to the Setting, so it applies to both direct changes and Registry writes.

## React to changes and apply values

Change callbacks run when the stored value changes:

```cpp
ApplicationSettings::WindowWidth.AddOnChanged(
    [](const int& previous, const int& current)
    {
        // Update dependent configuration state.
    }
);
```

Apply callbacks are invoked only when the application explicitly applies a Setting:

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

Changing a value does not apply it automatically. Both callback types run synchronously; exceptions from user callbacks propagate to the caller.

## Capture and restore values

A Registry snapshot contains copies of the currently registered values. It is independent of the Registry and can be passed to application-owned persistence code:

```cpp
const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();

for (const auto& entry : snapshot.Entries)
{
    // Store entry.Identifier and entry.Value using the application's format.
}
```

Restore a complete snapshot with:

```cpp
const auto result = registry.RestoreSnapshot(snapshot);
if (!result.Succeeded())
{
    // Inspect result.Status and result.FailedIdentifier.
}
```

Restoration checks identifiers and value types before changing settings. The mutation phase is not transactional: if a validator or callback throws, values restored earlier in the operation remain changed. Restoration does not apply values or write files.

## Track saved values

`IsModified()` compares a value with its default. `IsDirty()` compares it with the last value marked as saved:

```cpp
if (ApplicationSettings::WindowWidth.IsDirty())
{
    const auto snapshot = registry.GetSnapshot();

    if (SaveConfiguration(snapshot))
        ApplicationSettings::WindowWidth.MarkSaved();
}
```

`SaveConfiguration` represents persistence code owned by the application. Call `MarkSaved()` only after the corresponding value has been saved successfully.

## JSON support

For applications using nlohmann/json, enable the optional adapter instead of writing a codec layer yourself. See the [JSON Adapter guide](JSON_ADAPTER.md).
