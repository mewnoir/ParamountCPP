# Declarative Settings Architecture

## 1. Purpose

ParamountCPP is a C++20 library for declaring, managing, applying, and serializing application settings through ordinary, strongly typed C++ members.

The public API must prioritize direct member access. String identifiers are optional metadata for serialization, diagnostics, and dynamic tools; they are never required to declare, read, or update a setting.

The existing Registry-centered preview API is superseded by this design.

## 2. Public API Goals

- Declare settings as members of an application-owned settings type.
- Access values through their C++ member names.
- Support settings directly on the root settings object.
- Support optional, nested categories.
- Allow root settings and categories to coexist.
- Preserve the declared C++ value type.
- Declare callbacks inline with lambdas or pass existing callable functions.
- Allow callbacks and validators to be added or removed after construction.
- Keep serialization independent from the core library.
- Support built-in types, enums, standard containers where a converter exists, and user-defined types through converters.
- Give each settings object independent values and callback state.
- Avoid mandatory registration, string lookup, global registries, and third-party dependencies.

## 3. Declarative Model

The intended declaration shape is:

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

The declaration macros generate the member and its metadata registration together. This is generated metadata, not general-purpose reflection: C++20 does not provide standard reflection for arbitrary class members. The current macro declarations are covered by the project's compiler test matrix.

## 4. Ownership and Lifetime

A `Settings` object owns its metadata tree. Categories and settings are ordinary subobjects declared by the consumer. Metadata nodes register with their parent during construction and unregister during destruction.

Settings objects and categories are non-copyable and non-movable. Individual settings can be moved; the metadata parent relationship transfers only after the destination setting has been fully constructed. If construction fails, the original setting remains registered with its parent. A moved setting that outlives its former category is detached when that category is destroyed.

Settings and categories must not outlive their parent settings object. No global singleton or external registration token is required.

Callbacks that capture external objects remain subject to normal C++ lifetime rules. A callback capturing `this` must not be invoked after the captured object is destroyed. The library should provide callback removal and clear lifetime documentation rather than imply ownership of captured objects.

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
- Assignment may forward to `Set(value)`.
- `Reset()` restores the default through the normal mutation path.
- `IsModified()` compares current and default values when equality is available.
- `IsDirty()` compares current and saved values when equality is available.
- `MarkSaved()` advances the saved baseline after successful persistence.
- `Apply()` invokes apply callbacks without changing the stored value.

A rejected value must not modify the stored value. Change callbacks run only when the accepted value actually changes. Apply callbacks run only when explicitly requested. Callback dispatch uses a stable snapshot and preserves the state of registered callable objects.

## 6. Callback API

The same callback mechanism must accept lambdas, function pointers, and compatible function objects.

The intended declaration shape is:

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

Member functions can be connected through an explicit object and member-function pointer overload, or through a native C++ lambda capture. No C#-style lambda syntax is required.

Callback semantics:

- `OnChanged(previous, current)`: called after an accepted value change.
- `OnApply(value)`: called when the setting is explicitly applied.
- `Validate(value)`: rejects or accepts a candidate before mutation.

Callback lists are snapshotted before dispatch. The snapshot retains shared callback objects, so callbacks may register or clear callbacks during dispatch without invalidating the active iteration, and mutable callable state persists between invocations. If a change callback throws, the accepted value remains stored, the exception propagates, and remaining callbacks in that dispatch are skipped. Validators should be deterministic and free of side effects.

An additional reset callback is not needed initially because reset uses the normal mutation path and therefore triggers change notification when the value changes.

## 7. Metadata and Dynamic Access

Each generated node exposes its name, kind, type information, parent, and children. A setting node also exposes a type-erased value interface for generic tools and serialization adapters.

The metadata tree supports optional dynamic lookup by path, enumeration, inspection, and generic editing. These features are secondary: they must not impose string identifiers on the normal typed API.

Names generated from C++ member declarations are suitable defaults for serialization keys. Consumers may need an explicit stable serialization name to preserve file compatibility when a C++ member is renamed. That override must remain optional.

The metadata representation must not require RTTI if an equivalent type-erasure mechanism can be kept simple. If `std::type_index` is used, the supported compiler and shared-library constraints must be documented.

## 8. Serialization

The core library must not depend on JSON, TOML, YAML, XML, or a particular file API.

Serialization adapters traverse the metadata tree and use a converter registry to translate exact C++ types to and from a format-specific value representation.

The converter abstraction is format-neutral at the core boundary. Each adapter supplies its own format value type and converter registry.

Expected built-in converter coverage:

- `bool`
- Signed and unsigned integral types
- `float` and `double`
- `std::string`
- Enums through an explicit enum mapping or a user-supplied converter
- Standard containers when their element types have converters

Enums should prefer stable textual names when a mapping is registered. Numeric enum serialization may be offered explicitly, but should not be silently assumed to be stable across source changes.

User-defined types are supported by registering or specializing a converter. The core must not pretend arbitrary C++ structures can be reflected or serialized automatically in C++20.

Serialization should preserve the category hierarchy. Root settings are written at the document root; category members become nested objects. Unknown keys, missing settings, invalid values, and unsupported document versions need explicit, configurable handling.

File I/O remains outside the core. An adapter may serialize to and deserialize from an in-memory document; the application chooses paths and storage policy.

## 9. Optional JSON Adapter

The nlohmann/json integration remains optional. It should consume the metadata tree and use JSON converters without introducing JSON types into the core public headers.

The JSON document should include a format version and a nested settings object. Stable serialization names must be independent of C++ member names when explicitly configured.

The adapter should support default converters for fundamental types and strings. Enum mappings and custom user-defined converters must be supported without modifying the adapter implementation.

## 10. C++20 Constraints

C++20 has no standard facility for enumerating arbitrary data members of a class. The public declaration macros must emit both the actual member and the metadata registration. This is generated metadata, not general-purpose reflection.

The category macro must be tested with nested categories, mixed root/category declarations, callbacks, validators, custom types, multiple translation units, and supported compilers.

Do not add a reflection dependency until a prototype demonstrates a concrete benefit that cannot be achieved with the declaration macros.

## 11. Compatibility and Migration

The 0.1.0 preview is not API-stable and is intentionally being superseded. The new declarative API is a breaking redesign.

The previous `Setting<T>`, `Registry`, `Registration`, snapshot, and JSON adapter implementation must not constrain the new public API. Reuse behavior only when it fits the declarative ownership model and can be simplified.

The new release should clearly document that the old preview API is not source-compatible. Migration guidance should focus on the new direct-member declarations and, where practical, conversion of old flat JSON documents into the new hierarchical format.

## 12. Validation Priorities

Before considering the API stable, test:

1. Root-level settings without categories.
2. Mixed root settings and categories.
3. Nested categories.
4. Independent settings instances.
5. Built-in scalar types and strings.
6. Enum converters and unknown enum values.
7. Custom converters for user-defined types.
8. Inline lambdas, function pointers, function objects, and member callbacks.
9. Validation rejection and callback ordering.
10. Reset, dirty tracking, and saved baselines.
11. Serialization round trips and malformed documents.
12. Stable serialization names and version handling.
13. Destruction order and callback capture lifetime.
14. Multiple translation units and supported compilers.
15. Installed-package consumer tests.
