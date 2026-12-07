# Using ParamountCPP

This guide describes the declarative settings API currently under development. The API is a preview and may change before its first stable release.

## Declare settings

Derive an application settings type from `Paramount::Settings`. Declare values as members using `PARAMOUNT_SETTING`:

```cpp
#include <Paramount/paramount.h>

class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, WindowWidth, 1280);
    PARAMOUNT_SETTING(bool, VSync, true);
    PARAMOUNT_SETTING(float, Gamma, 2.2f);
};
```

The declared C++ type determines the setting value type. No string identifier is required. The member name is used as its default metadata name.

## Optional categories

Categories are optional. Root-level settings and categories can coexist:

```cpp
class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(std::string, ProfileName, "Default");

    PARAMOUNT_CATEGORY(Window,
    {
        PARAMOUNT_SETTING(int, Width, 1280);
        PARAMOUNT_SETTING(int, Height, 720);
    });

    PARAMOUNT_SETTING(bool, EnableLogging, true);
};
```

Categories can be nested:

```cpp
PARAMOUNT_CATEGORY(Graphics,
{
    PARAMOUNT_SETTING(float, Gamma, 2.2f);

    PARAMOUNT_CATEGORY(Advanced,
    {
        PARAMOUNT_SETTING(int, AnisotropicFiltering, 16);
    });
});
```

## Access values

Each settings object owns its own values:

```cpp
ApplicationSettings settings;

settings.ProfileName.Set("Developer");
settings.Window.Width.Set(1920);
settings.Window.Height = 1080;
settings.EnableLogging = false;

const int width = settings.Window.Width.Get();
```

A second `ApplicationSettings` object has independent values and callbacks. Settings objects are intentionally non-copyable and non-movable while their metadata tree uses references to declared subobjects. Individual settings can be moved, but moving one out of its category removes its parent relationship when that category is destroyed.

## Value state

Settings expose separate comparisons for defaults and persisted values:

- `IsModified()` reports whether the current value differs from its default.
- `IsDirty()` reports whether the current value differs from the last saved baseline.
- `MarkSaved()` records the current value as the new saved baseline.
- `Reset()` restores the default through the normal change path.

The comparison functions are available when the setting type supports equality comparison. The core does not perform file I/O. Call `MarkSaved()` only after the application has successfully persisted the corresponding data.

## Callbacks and validation

Callbacks accept native C++ callables, including lambdas and function pointers:

```cpp
void ApplyWindowWidth(const int& width);

class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, WindowWidth, 1280)
        .OnChanged(
            [](const int& previous, const int& current)
            {
                NotifyWindowWidthChanged(previous, current);
            }
        )
        .OnApply(&ApplyWindowWidth);
};
```

Callbacks can also be connected after construction:

```cpp
settings.WindowWidth.OnApply(
    [&window](const int& width)
    {
        window.Resize(width);
    }
);
```

An existing instance method can be bound without writing a forwarding lambda:

```cpp
settings.WindowWidth.OnChanged(
    this,
    &Application::HandleWindowWidthChanged
);
```

The object pointer is non-owning. It must remain valid whenever the callback can run.

A callback capturing an object does not extend that object's lifetime. Clear callbacks before destroying any captured object if the setting may outlive it.

- `OnChanged(previous, current)` runs after an accepted value change, but not when the value is unchanged. The callback list is snapshotted before the value is changed, so callbacks may register or clear callbacks without invalidating the active iteration. Stateful callable instances retain their state between invocations.
- `OnApply(value)` runs only when `Apply()` is called. Its callback list is also snapshotted before invocation, and stateful callable instances retain their state between invocations.
- If an `OnChanged` callback throws, the new value remains stored and the exception propagates. Remaining callbacks in that invocation are not called.
- If an `OnApply` callback throws, the exception propagates and remaining callbacks in that invocation are not called.
- `Validate(value)` checks a candidate before it is stored and verifies the default and current values when the validator is installed. Validators should be deterministic and free of side effects.
- `Set(value)` returns `false` when validation rejects the candidate.
- Assignment forwards to `Set(value)` and throws `std::invalid_argument` when validation rejects the value.
- `ClearOnChanged()`, `ClearOnApply()`, and `ClearValidator()` remove the corresponding registered callbacks or validator.

## Built-in and custom types

The setting preserves its exact C++ type. The core supports ordinary copyable value types, including arithmetic types, strings, and enums. Serialization support is supplied separately by format-specific converters.

A type being valid as a C++ setting does not automatically make it serializable. Custom structures and enums require an adapter converter or explicit mapping.

## Dynamic metadata

The declaration macros generate metadata alongside the actual C++ members. The metadata tree exposes names, categories, and exact value types for generic tools and serialization adapters.

Dynamic path lookup is secondary to direct member access:

```cpp
Paramount::SettingBase* setting =
    Paramount::FindSetting(settings, "Window.Width");
```

Lookup paths use declared C++ member names, not JSON serialization-name overrides. The path is metadata, not the setting's identity in ordinary application code.

## Current limitations

- The declarative API is under active development.
- The JSON adapter is optional and requires nlohmann/json 3.11 or newer when enabled.
- Settings values must be copy constructible and copy assignable.
- The metadata declaration macros generate metadata for declared members; they are not general-purpose C++ reflection.
