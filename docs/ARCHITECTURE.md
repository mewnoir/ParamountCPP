# Declarative Settings Architecture

## 1. Purpose

ParamountCPP is a C++20 library for declaring, managing, applying, and serializing application settings through ordinary, strongly typed C++ members.

The public API prioritizes direct member access. String names are metadata for serialization, diagnostics, and dynamic tools; they are not required to declare, read, or update a setting.

The Registry-centered 0.1.0 preview API is superseded by this design.

## 2. Public API Goals

- Declare settings as members of an application-owned settings type.
- Access values through their C++ member names.
- Support settings directly on the root settings object.
- Support optional, nested categories.
- Allow root settings and categories to coexist.
- Preserve the declared C++ value type.
- Declare callbacks inline with lambdas or pass existing callable functions.
- Allow callbacks and validators to be added or cleared after construction.
- Keep serialization independent from the core library.
- Give each settings object independent values and callback state.
- Avoid mandatory registration, string lookup, global registries, and third-party dependencies.

## 3. Declarative Model

The declaration shape is:

```cpp
enum class GraphicsQuality
{
    Low,
    Medium,
    High
};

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

    PARAMOUNT_CATEGORY(Graphics,
    {
        PARAMOUNT_SETTING(GraphicsQuality, Quality, GraphicsQuality::High);
        PARAMOUNT_SETTING(float, Gamma, 2.2f);
    });
};
```

Access is direct and strongly typed:

```cpp
ApplicationSettings settings;

settings.WindowWidth.Set(1920);
settings.VSync = false;
settings.Window.Width.Set(1920);
settings.Graphics.Quality.Set(GraphicsQuality::High);
```

Categories are optional. A settings type may contain only root settings, only categories, or a mixture of both. Categories may contain settings and nested categories.

The declaration macros generate the member and its metadata registration together. This is generated metadata, not general-purpose reflection: C++20 does not provide standard reflection for arbitrary class members.

## 4. Ownership and Lifetime

A `Settings` object owns its metadata tree. Categories and settings are ordinary subobjects declared by the consumer. Metadata nodes register with their parent during construction and unregister during destruction.

Settings objects and categories are non-copyable and non-movable. Individual settings can be moved; the metadata parent relationship transfers only after the destination setting has been fully constructed. If construction fails, the original setting remains registered with its parent. A moved setting that outlives its former category is detached when that category is destroyed.

Settings and categories must not outlive their parent settings object. No global singleton or external registration token is required.

Callbacks that capture external objects remain subject to normal C++ lifetime rules. A callback capturing `this` must not be invoked after the captured object is destroyed. Callback lists can be cleared, but the library does not own or extend the lifetime of captured objects.

## 5. Setting Runtime

A setting stores:

- Its exact C++ value type.
- Its default value.
- Its current value.
- Its saved-value baseline.
- Optional validation logic.
- Zero or more change callbacks.
- Zero or more apply callbacks.
- Generated metadata such as its member name and parent category.

The typed API is primary:

- `Get()` returns the current value.
- `Set(value)` validates and updates the value.
- Assignment forwards to `Set(value)` and throws `std::invalid_argument` when validation rejects the value.
- `Reset()` restores the default through the normal mutation path.
- `IsModified()` compares current and default values when equality is available.
- `IsDirty()` compares current and saved values when equality is available.
- `MarkSaved()` advances the saved baseline.
- `Apply()` invokes apply callbacks without changing the stored value.

A rejected value does not modify the stored value. Change callbacks run only when the accepted value actually changes. Apply callbacks run only when explicitly requested. Callback dispatch uses a stable snapshot and preserves the state of registered callable objects.

The core requires setting value types to be copy constructible and copy assignable. Equality-based state queries are available only when the value type supports equality comparison.

## 6. Callback API

The callback mechanism accepts lambdas, function pointers, and compatible function objects.

```cpp
PARAMOUNT_SETTING(int, Width, 1280)
    .OnChanged(
        [](const int& previous, const int& current)
        {
            UpdateWindowWidth(current);
        }
    )
    .OnApply(&ApplyWindowWidth);
```

Callbacks may also be connected after construction:

```cpp
settings.Window.Width.OnChanged(&HandleWidthChanged);
settings.Window.Width.OnApply(&ApplyWindowWidth);
```

Member functions can be connected through an explicit object and member-function pointer overload, or through a native C++ lambda capture.

Callback semantics:

- `OnChanged(previous, current)`: called after an accepted value change, but not when the value is unchanged.
- `OnApply(value)`: called when the setting is explicitly applied.
- `Validate(value)`: rejects or accepts a candidate before mutation and verifies the default and current values when installed.
- `ClearOnChanged()`, `ClearOnApply()`, and `ClearValidator()`: clear the corresponding callbacks or validator.

Callback lists are snapshotted before dispatch. The snapshot retains shared callback objects, so callbacks may register or clear callbacks during dispatch without invalidating the active iteration, and mutable callable state persists between invocations. If a change callback throws, the accepted value remains stored, the exception propagates, and remaining callbacks in that dispatch are skipped. If an apply callback throws, the exception propagates and remaining callbacks in that dispatch are skipped.

Validators should be deterministic and free of side effects. The JSON adapter can evaluate a validator more than once during a restore operation.

## 7. Metadata and Dynamic Access

Each generated node exposes its declared name, serialization name, kind, parent relationship, and children. A setting node also exposes a type-erased value interface for generic tools and serialization adapters.

The current implementation uses `std::any` for type-erased values and `std::type_info` / RTTI for runtime type identification. Consumers must compile with RTTI enabled.

The metadata tree supports enumeration and optional dynamic lookup by a dot-separated path. `FindSetting(category, path)` resolves declared C++ member names. It does not resolve `.Named()` serialization-name overrides. Dynamic access is secondary and must not impose string identifiers on the normal typed API.

Names generated from C++ member declarations are the default serialization names. Consumers can override a setting's serialization name with `.Named("stable_name")` or `SetSerializationName("stable_name")` to preserve document compatibility when a C++ member is renamed. Sibling names in each category must remain unique for JSON serialization.

## 8. Serialization Boundary

The core library does not depend on JSON, TOML, YAML, XML, or a particular file API.

The core exposes metadata and type-erased setting values. Format-specific adapters traverse that metadata and maintain their own converter registries and format value types. The core does not currently provide a shared, format-neutral converter registry.

File I/O remains outside the core. An adapter may serialize to and deserialize from an in-memory document; the application chooses paths and storage policy.

## 9. Optional JSON Adapter

The optional nlohmann/json adapter is provided by `<Paramount/adapters/json.h>` and the `Paramount::Json` CMake target. Enabling it requires nlohmann/json 3.11 or newer. The core target does not require that dependency.

The adapter's codec registry provides converters for boolean, character, signed and unsigned integral, floating-point, and string types. Enums can be mapped to stable textual names with `RegisterEnum<T>()`. Application-defined types can register explicit encoders and decoders with `Register<T>()`, or use `RegisterDefault<T>()` when nlohmann/json already supports the type.

The JSON document contains an integer `version` and an object named `settings`. Root settings are stored directly in `settings`; categories become nested JSON objects. The current format version is 1.

Deserialization reports explicit statuses for malformed documents, unsupported versions, unknown settings, missing converters, invalid values, and invalid settings schemas. It decodes the document and pre-validates all decoded values before applying any of them. A decode or preflight validation failure leaves setting values unchanged. Validators are evaluated again during application to preserve the normal `Set()` contract. If a change callback throws during application, values already applied are not rolled back because callback side effects cannot be made transactional.

Serialization rejects duplicate sibling names before writing the document. Deserialization rejects a settings schema with duplicate sibling names before applying values. The application remains responsible for file I/O and for calling `MarkSaved()` after successful persistence.

## 10. C++20 Constraints

C++20 has no standard facility for enumerating arbitrary data members of a class. The public declaration macros emit both the actual member and its metadata registration. This is generated metadata, not general-purpose reflection.

The macro declarations are validated through the project's compiler test matrix. The implementation should continue to avoid a reflection dependency unless a tested prototype demonstrates a concrete benefit that cannot be achieved with the declaration macros.

## 11. Compatibility and Migration

The 0.1.0 preview is not API-stable and is intentionally superseded. The declarative API is a breaking redesign and is not source-compatible with the previous Registry-centered API.

The old `Setting<T>`, `Registry`, `Registration`, snapshot, and JSON adapter model is not part of the new public API. Existing applications must redeclare settings as members of a `Paramount::Settings`-derived type and update code to use direct member access.

The JSON document structure is also different: the new adapter uses a versioned `settings` object and nested category objects. Existing preview JSON files may require an application-specific conversion before they can be loaded by the new adapter.

## 12. Validation Coverage

The current project validation includes:

- Root-level settings, mixed root/category declarations, and nested categories.
- Independent settings instances.
- Built-in scalar values, strings, enum mappings, and custom JSON converters.
- Inline callbacks, function pointers, function objects, and member-function callbacks.
- Validator rejection, callback mutation during dispatch, stateful callbacks, and callback exception behavior.
- Reset, modified-state tracking, and saved baselines.
- JSON round trips, malformed documents, unknown settings, unsupported versions, missing converters, invalid values, and duplicate serialization names.
- Installed-package consumer tests for the core package and optional JSON adapter.
- Core CI builds and tests on Windows, Linux, and macOS; the optional JSON adapter and its installed consumer are tested on Linux.
