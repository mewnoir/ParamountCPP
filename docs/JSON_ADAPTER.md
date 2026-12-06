# JSON Adapter

The optional JSON adapter uses [nlohmann/json](https://github.com/nlohmann/json). The ParamountCPP core does not depend on it.

## Enable the adapter

The adapter is disabled by default. Enable it when configuring ParamountCPP:

```powershell
cmake -S . -B out/build/json-adapter -G Ninja -DCMAKE_BUILD_TYPE=Debug -DPARAMOUNTCPP_BUILD_JSON_ADAPTER=ON -DPARAMOUNTCPP_FETCH_JSON_DEPENDENCY=ON
cmake --build out/build/json-adapter
ctest --test-dir out/build/json-adapter --output-on-failure
```

When `PARAMOUNTCPP_FETCH_JSON_DEPENDENCY` is enabled, CMake first searches for an installed nlohmann/json package and fetches version 3.12.0 only when no suitable package is available. Leave this option disabled when your build environment already provides the dependency.

The adapter exports the optional `Paramount::Json` target. Request the component in your application:

```cmake
find_package(ParamountCPP CONFIG REQUIRED COMPONENTS Json)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::Json
)
```

Consumers of `Paramount::Json` must make a compatible nlohmann/json CMake package available to their own build. Fetching the dependency while building ParamountCPP does not bundle it for downstream applications.

Include the adapter header:

```cpp
#include <Paramount/adapters/json.h>
```

## Serialize and restore settings

The adapter serializes the values captured by a Registry. It does not serialize callbacks, validators, category metadata, defaults, saved-state baselines, or application state.

```cpp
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

The document stores a format version and values keyed by Setting identifier:

```json
{
    "version": 1,
    "settings": {
        "graphics.vsync": true,
        "window.width": 1920
    }
}
```

Only identifiers present in the document are restored. Missing identifiers retain their current values. Unknown identifiers are rejected by default; set `DeserializeOptions::IgnoreUnknownSettings` to `true` to ignore them.

The adapter decodes all values before changing the Registry. Once restoration begins, normal validators and change callbacks run. Their exceptions propagate, and earlier changes are not rolled back. Deserialization does not call `Apply()`, `MarkSaved()`, or perform file I/O.

## Custom value types

The adapter includes codecs for common scalar types. Register a default nlohmann conversion for a type that already supports it:

```cpp
codecs.RegisterDefault<std::vector<int>>();
```

For application-specific types, provide explicit encoder and decoder functions:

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

Codecs are selected by exact C++ type. Registering another codec for the same type replaces the previous one. Keep the application-owned `CodecRegistry` alive while serialization or deserialization uses it.
