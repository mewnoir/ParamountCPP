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

Copy-constructible, copy-assignable value types are supported even when they explicitly delete their move constructor and move-assignment operator. Setting constructors and `Set()` accept both lvalues and rvalues; rvalues are moved only when the move constructor is non-throwing, otherwise they are copied. This also allows copy-only values to be supplied directly as temporaries.

Choose the declaration pattern according to ownership and initialization needs:

- Use an `inline` namespace-scope Setting for simple application-wide settings declared in a header.
- Use a function-local static accessor when lazy initialization or cross-translation-unit initialization order matters.
- Use an instance member when each application, profile, session, or component instance needs independent state.

Avoid making a global Registry depend on global Setting initialization. Prefer constructing the Registry in an application-owned object or in `main`, then registering Settings explicitly. Do not use a Setting constructor to access other global objects whose initialization order may be unspecified.

A Setting's lifetime must cover every active Registration and every operation that is currently using it. This includes in-flight Registry calls and callback or validator dispatch, even if a callback resets the Registration while that operation is running. Unregistering a Setting does not cancel an operation already executing on it. Static storage duration often makes this straightforward, but it does not make destruction-order dependencies safe automatically. In particular, avoid callbacks that capture shorter-lived objects by reference unless those callbacks are removed before the captured objects are destroyed.

## Register Settings

A Registry provides dynamic lookup and bulk operations. Registering a Setting returns a move-only RAII object:

```cpp
UserPreferences preferences;
Paramount::Registry registry;

auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);
auto profileRegistration = registry.Register(preferences.ProfileName);
```

The Setting must outlive every active Registration that refers to it and every in-flight operation using it. Declare the Setting before its Registry and declare Registration objects after the Registry when they are local variables. C++ destroys local variables in reverse declaration order, so the registrations are released before the Registry and Settings.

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

Typed Registry reads also verify that the same registration remains active after copying the value. If a user-defined value copy operation unregisters or replaces that registration, `Registry::Get<T>()` returns an empty `std::optional` rather than returning a value captured from a registration that is no longer current. This does not extend the Setting's lifetime; the consumer must still honor the Setting lifetime contract.

`Registry::Set` reports whether the identifier and value type were accepted. It returns `true` even when an equality-comparable Setting already contains the supplied value and no change notification is emitted.

Registry operations resolve a Setting before invoking its behavior. If that Setting unregisters itself during a change or apply callback, the current operation still completes unless user code throws. This applies to `Set`, `RestoreValue`, `RestoreSnapshot`, `Apply`, and `ApplyAll`. `MarkSaved` also completes if a user-defined value copy unregisters the Setting while its saved baseline is being prepared. Bulk operations still recheck registration identities before starting each later target, so removed or replaced registrations are not used for subsequent entries. In every case, the Setting must remain alive until the in-flight operation returns.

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

The validator is called synchronously and should be deterministic for the same input. The active validator is retained by shared ownership during invocation, so replacing or clearing the stored validator cannot destroy the callable while it is running; such changes affect subsequent validations. A validator should not modify the Setting's value while validating it or rely on unsynchronized mutable state. The consumer remains responsible for any external state captured by the validator.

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

Callback lists are snapshotted before invocation using shared ownership of the callback objects, so preparing a snapshot does not copy user-defined callback targets. The previous value, candidate value, and callback snapshot are prepared before the stored value is assigned, so exceptions during that preparation leave the current value unchanged and do not emit notifications. The value type's assignment operator may still provide only its own exception guarantee. Adding or removing callbacks during an invocation affects later invocations, not the active snapshot. Re-entrant Setting modifications are permitted. Callback exceptions propagate to the caller; they do not roll back a value that has already changed.

`Registry::ApplyAll()` captures the registrations present when the operation starts and applies them in deterministic, case-sensitive identifier order. Registrations added during an apply callback are deferred until a later `ApplyAll()` call. Registrations removed or replaced before their turn are skipped; a replacement with the same identifier is not applied by the active pass.

Bulk application is not transactional. If an apply callback throws, the exception propagates immediately and no later callbacks or Settings in the active pass are applied. Effects from Settings and callbacks that completed earlier remain in place. If one callback throws, later callbacks for that same Setting are also skipped. A subsequent `ApplyAll()` call can be made after the failure is handled.

## Snapshots and Restoration

ParamountCPP exposes a format-independent snapshot of the values currently registered in a Registry:

```cpp
const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();

for (const auto& entry : snapshot.Entries)
{
    // Serialize entry.Identifier and entry.Value using the application's format.
}
```

Each snapshot entry contains a Setting identifier and its current value in `std::any`. Entries are returned in case-sensitive identifier order. The snapshot owns copies of the captured values and can outlive the Registry and its registrations. Registry enumeration snapshots registration identities before invoking user-defined value copy operations. If a value copy unregisters or replaces its own registration, that entry is omitted from the resulting snapshot.

A consumer can restore entries individually, including into another Registry with matching identifiers and value types:

```cpp
for (const auto& entry : snapshot.Entries)
{
    if (!registry.RestoreValue(entry))
    {
        // Handle a missing identifier or a value type mismatch.
    }
}
```

`RestoreValue` uses the same mutation path as `Registry::Set`. It returns `false` when the identifier is not registered or the stored `std::any` type does not match. Setting validators and change callbacks are respected; validation and callback exceptions propagate to the caller. Restoring an equivalent value does not emit a change callback when the value type supports equality comparison.

Restoration does not apply settings, save data, or update a saved-value baseline. A loop over snapshot entries is consumer-controlled and is not transactional: earlier entries remain restored if a later entry fails.

## Modification and Saved-State Tracking

A Setting exposes two different comparisons when its value type supports equality:

- `IsModified()` compares the current value with the Setting's default value.
- `IsDirty()` compares the current value with the last value explicitly marked as saved.

The saved baseline starts as a copy of the default value. It can be advanced after the consumer has successfully persisted the current state:

```cpp
if (ApplicationSettings::WindowWidth.IsDirty())
{
    const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();

    if (SaveConfiguration(snapshot))
        ApplicationSettings::WindowWidth.MarkSaved();
}
```

`SaveConfiguration` above represents consumer-owned persistence code, not a ParamountCPP function. Call `MarkSaved()` only after the consumer has successfully saved the relevant value. It prepares a replacement baseline before committing it, so a copy failure leaves the previous baseline intact. Marking a Setting as saved does not serialize, apply, or modify its current value and does not invoke callbacks.

The two queries are intentionally independent. A Setting may differ from its default while being clean because that value was saved. Conversely, resetting a Setting to its default may make it unmodified but dirty if the saved value was different.

Dirty and modified queries are available only when the value type supports equality comparison. `MarkSaved()` is available for every supported Setting value type, including copy-only and non-equality-comparable types.

A Registry can enumerate the dirty state of all registered Settings and advance one Setting's saved baseline by identifier:

```cpp
for (const auto& state : registry.GetDirtyStates())
{
    if (!state.IsDirty.has_value())
    {
        // This value type does not support equality-based dirty tracking.
        continue;
    }

    if (*state.IsDirty)
    {
        // Include this Setting in the persistence operation.
    }
}

const auto dirtyStates = registry.GetDirtyStates();
const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();

if (SaveConfiguration(snapshot))
{
    for (const auto& state : dirtyStates)
    {
        if (state.IsDirty.value_or(false))
            registry.MarkSaved(state.Identifier);
    }
}
```

`GetDirtyStates()` returns registered Settings in deterministic identifier order. `IsDirty` contains `true` or `false` for equality-comparable value types and `std::nullopt` when equality-based tracking is unavailable. Non-comparable Settings are not silently reported as clean. The Registry captures registration identities before invoking user-defined equality operators and rechecks them afterward. A Setting unregistered or replaced during its own comparison is omitted from the result.

`Registry::MarkSaved(identifier)` returns `false` if the identifier is not registered. Otherwise it advances only that Setting's saved baseline and returns `true`. It does not modify the current value or invoke callbacks.

There is intentionally no `MarkAllSaved()` operation. A bulk operation that copies several arbitrary user-defined value types could throw after updating only part of the Registry, creating an ambiguous persistence baseline. Consumers should mark the successfully persisted Settings individually and handle any exception explicitly. A future batch API would need a stronger, well-defined exception-safety contract.

A complete snapshot can be restored with a preflight pass:

```cpp
const Paramount::SnapshotRestoreResult result = registry.RestoreSnapshot(snapshot);

if (!result.Succeeded())
{
    // Handle result.Status and result.FailedIdentifier.
}
```

The preflight checks all identifiers, exact value types, and duplicate identifiers before changing any Setting. A preflight failure therefore leaves the Registry unchanged. Successful restoration follows the snapshot entry order and reports the number of restored entries.

The mutation phase is not transactional. Validator or callback exceptions propagate; earlier entries remain restored, and the Setting whose callback throws may already have been mutated. No rollback is attempted because callbacks may have irreversible external effects.

The snapshot is copied before restoration begins. Each target's registration identity is also checked immediately before mutation. If a change callback unregisters or replaces a Setting that has not yet been restored, the operation stops with `SnapshotRestoreStatus::RegistrationChanged`. The result reports the affected identifier and the number of entries already restored; the replacement registration is not modified.

## Persistence Boundary

ParamountCPP does not read or write configuration files. A consumer serializes `RegistrySnapshot` entries using its chosen format and storage system. The snapshot is a transport-neutral value container, not a serialization format or a persistent storage contract.

Applying, saving, and restoring values remain explicit, independent consumer operations.

## Build the Installed-Package Example

The repository contains a complete example in `examples/basic_usage`. It is also built and executed by the `ParamountCPPInstallConsumer` CTest test, which installs the current build into a temporary prefix and configures the example through `find_package(ParamountCPP CONFIG REQUIRED)`.

To build it manually after installing ParamountCPP:

```powershell
cmake -S examples/basic_usage -B out/example-build -DCMAKE_PREFIX_PATH="$PWD/out/install/x64-debug"
cmake --build out/example-build
ctest --test-dir out/example-build --output-on-failure
```


## Optional JSON Integration

ParamountCPP provides an optional nlohmann/json adapter without adding a serialization dependency to the core. See [JSON Adapter](JSON_ADAPTER.md) for build configuration, codec registration, serialization, partial restoration, and package integration.
