# JSON Adapter

The optional JSON adapter uses [nlohmann/json](https://github.com/nlohmann/json). The core library does not include JSON headers or depend on JSON types.

## Enable the adapter

Install nlohmann/json 3.11 or newer and enable the adapter when configuring ParamountCPP:

```powershell
cmake -S . -B out/build/json -DCMAKE_BUILD_TYPE=Debug -DPARAMOUNTCPP_BUILD_JSON_ADAPTER=ON
cmake --build out/build/json --config Debug
ctest --test-dir out/build/json -C Debug --output-on-failure
cmake --install out/build/json --config Debug --prefix out/install/json
```

The adapter exports the optional `Paramount::Json` target:

```cmake
find_package(ParamountCPP CONFIG REQUIRED COMPONENTS Json)

target_link_libraries(
    MyApplication
    PRIVATE
        Paramount::Json
)
```

Include the adapter separately:

```cpp
#include <Paramount/adapters/json.h>
```

## Built-in converters

The codec registry includes converters for booleans, character types, signed and unsigned integral types, floating-point types, and `std::string`.

## Enum mappings

Enums should normally be serialized by stable names rather than their underlying numeric values:

```cpp
enum class Quality
{
    Low,
    Medium,
    High
};

Paramount::Adapters::Json::CodecRegistry codecs;

codecs.RegisterEnum<Quality>({
    { Quality::Low, "Low" },
    { Quality::Medium, "Medium" },
    { Quality::High, "High" }
});
```

An unknown enum name is rejected during deserialization. An enum value without a registered name is rejected during serialization.

## Custom converters

Register an encoder and decoder for an application-defined type:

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

Types already supported by nlohmann/json can use `RegisterDefault<T>()`. A custom converter registered for an exact C++ type replaces its existing codec.

## Serialize and deserialize

```cpp
ApplicationSettings settings;
Paramount::Adapters::Json::CodecRegistry codecs;

// Register enum and custom-type converters before serialization.

const auto document = Paramount::Adapters::Json::Serialize(settings, codecs);
const auto result = Paramount::Adapters::Json::Deserialize(settings, document, codecs);

if (!result.Succeeded())
{
    // Handle the reported status, path, and message.
}
```

The document contains a format version and a nested `settings` object. Root-level settings are stored directly in that object. Categories become nested JSON objects. A setting's serialization name defaults to its C++ member name and can be overridden with `.Named("stable_name")`.

The adapter converts settings to and from an in-memory JSON value. It does not open files or choose a storage location. The application owns file I/O and should call `MarkSaved()` only after the serialized data has been successfully persisted. After a successful restore, the application can also call `MarkSaved()` if the restored values represent the new saved baseline.

Deserialization decodes the complete document and validates every decoded value before applying any setting. Each decoded value is checked during preflight and checked again by the setting when it is applied. This preserves the setting's normal validation guarantees even if callbacks change other settings' validators during application. A decoding or preflight validation failure therefore leaves all setting values unchanged. Once application begins, change callbacks run normally; if a callback throws, values already applied are not rolled back because callback side effects cannot be made transactional. Validators should be deterministic and free of side effects because they can be evaluated more than once during deserialization.

## Serialization name uniqueness

Serialization names must be unique among siblings in each category. This applies to settings and categories alike, including root-level members. The adapter checks the complete settings metadata tree before serializing or deserializing.

Serialization throws `std::invalid_argument` when duplicate names are found. Deserialization returns `DeserializeStatus::InvalidSettingsSchema` and reports the ambiguous path in `FailedPath`. Rename one of the members with `.Named("stable_name")` or `SetSerializationName("stable_name")` to resolve the conflict.
