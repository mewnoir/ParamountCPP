# JSON Adapter

The JSON adapter is an optional integration built on [nlohmann/json](https://github.com/nlohmann/json). The ParamountCPP core does not include or depend on this library.

## Enable the Adapter

The adapter is disabled by default. Enable it explicitly when configuring ParamountCPP:

```powershell
cmake -S . -B out/build/json-adapter -G Ninja -DCMAKE_BUILD_TYPE=Debug -DPARAMOUNTCPP_BUILD_JSON_ADAPTER=ON -DPARAMOUNTCPP_FETCH_JSON_DEPENDENCY=ON
cmake --build out/build/json-adapter
ctest --test-dir out/build/json-adapter --output-on-failure
```

When `PARAMOUNTCPP_FETCH_JSON_DEPENDENCY` is enabled, CMake first searches for an installed nlohmann/json package and fetches version 3.12.0 only when no suitable package is available. Leave this option disabled when the dependency is already provided by the consuming environment.

The installed package exports an optional `Paramount::Json` target. Consumers request the component explicitly:

```cmake
find_package(ParamountCPP CONFIG REQUIRED COMPONENTS Json)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::Json
)
```

Consumers that only use the core continue to use `find_package(ParamountCPP CONFIG REQUIRED)` and `Paramount::ParamountCPP`; they do not need nlohmann/json.

When the `Json` component is requested, the package configuration locates nlohmann/json and attaches `nlohmann_json::nlohmann_json` to the imported `Paramount::Json` target. Consumers of `Paramount::Json` must therefore make a compatible nlohmann/json CMake package available to `find_dependency`, typically by installing nlohmann/json through their package manager or dependency provider. Fetching nlohmann/json with `PARAMOUNTCPP_FETCH_JSON_DEPENDENCY` makes it available while building ParamountCPP; it does not bundle or install that dependency for downstream applications.

The adapter's build-tree target links to nlohmann/json directly. Its installed export intentionally leaves that external dependency out of the generated export file; the package configuration attaches the dependency after loading the exported target. This avoids requiring a fetched, non-imported FetchContent target to belong to ParamountCPP's install export set.

## Serialize and Restore Settings

The JSON adapter serializes the values in a Registry snapshot. It does not serialize callbacks, validators, category metadata, defaults, dirty-state baselines, or application state.

```cpp
#include <Paramount/adapters/json.h>

Paramount::Registry registry;
Paramount::Setting<int> WindowWidth{ "window.width", 1280 };
Paramount::Setting<bool> VSync{ "graphics.vsync", true };

auto widthRegistration = registry.Register(WindowWidth);
auto vsyncRegistration = registry.Register(VSync);

Paramount::Adapters::Json::CodecRegistry codecs;

nlohmann::json configuration =
    Paramount::Adapters::Json::Serialize(registry, codecs);

configuration["settings"]["window.width"] = 1920;

const auto result = Paramount::Adapters::Json::Deserialize(
    registry,
    configuration,
    codecs
);

if (!result.Succeeded())
{
    // Inspect result.Status, result.FailedIdentifier, and result.Message.
}
```

The document has a versioned, identifier-keyed structure:

```json
{
    "version": 1,
    "settings": {
        "graphics.vsync": true,
        "window.width": 1920
    }
}
```

Only identifiers present in the document are restored. Registered Settings omitted from `settings` retain their current values. Unknown identifiers are rejected by default. Set `DeserializeOptions::IgnoreUnknownSettings` to `true` to ignore unknown entries, which can be useful when loading a configuration produced by a newer application version.

All values are decoded before the Registry is modified. Invalid document structure, unsupported versions, unknown identifiers, missing codecs, and decoding errors therefore leave Settings unchanged. Once restoration begins, the operation follows `Registry::RestoreSnapshot()` semantics: validators and change callbacks run normally, their exceptions propagate, and callback side effects are not rolled back.

Deserialization does not call `Apply()`, `MarkSaved()`, or write files. The application remains responsible for applying restored values and deciding when a configuration has been persisted.

## Built-in and Custom Codecs

`CodecRegistry` includes codecs for `bool`, `int`, `unsigned int`, `std::int64_t`, `std::uint64_t`, `float`, `double`, and `std::string`.

Register a default nlohmann conversion for another supported type:

```cpp
codecs.RegisterDefault<std::vector<int>>();
```

Register explicit conversions for application-specific types:

```cpp
struct Color
{
    int Red = 0;
    int Green = 0;
    int Blue = 0;
};

codecs.Register<Color>(
    [](const Color& color)
    {
        return nlohmann::json{
            { "red", color.Red },
            { "green", color.Green },
            { "blue", color.Blue }
        };
    },
    [](const nlohmann::json& value)
    {
        return Color{
            value.at("red").get<int>(),
            value.at("green").get<int>(),
            value.at("blue").get<int>()
        };
    }
);
```

A codec is selected by the exact C++ value type. No implicit type conversions are performed. A type without a registered codec causes serialization to throw `std::invalid_argument`; deserialization reports `DeserializeStatus::MissingCodec`.

The codec registry is application-owned. Keep it alive for as long as serialization or deserialization operations use it. Registering a codec for an existing type replaces the previous codec.
