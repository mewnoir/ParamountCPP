#include <Paramount/adapters/json.h>

#include <iostream>
#include <optional>
#include <source_location>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
    using Paramount::Adapters::Json::CodecRegistry;
    using Paramount::Adapters::Json::Deserialize;
    using Paramount::Adapters::Json::DeserializeOptions;
    using Paramount::Adapters::Json::DeserializeStatus;
    using Paramount::Adapters::Json::JsonValue;
    using Paramount::Adapters::Json::Serialize;

    struct Color
    {
        int Red = 0;
        int Green = 0;
        int Blue = 0;
    };

    void Require(
        bool condition,
        std::string details = {},
        const std::source_location& location = std::source_location::current()
    )
    {
        if (!condition)
        {
            throw std::runtime_error{
                std::string{ "JSON adapter assertion failed at line " }
                + std::to_string(location.line())
                + ". "
                + details
            };
        }
    }

    void TestRoundTripAndCustomCodec()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<std::string> profile{ "profile.name", "Default" };
        Paramount::Setting<Color> accent{ "graphics.accent", Color{ 10, 20, 30 } };

        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto profileRegistration = registry.Register(profile);
        auto accentRegistration = registry.Register(accent);

        CodecRegistry codecs;
        codecs.Register<Color>(
            [](const Color& color)
            {
                return JsonValue{
                    { "red", color.Red },
                    { "green", color.Green },
                    { "blue", color.Blue }
                };
            },
            [](const JsonValue& value)
            {
                return Color{
                    value.at("red").get<int>(),
                    value.at("green").get<int>(),
                    value.at("blue").get<int>()
                };
            }
        );

        const JsonValue saved = Serialize(registry, codecs);

        Require(saved.at("version") == 1);
        Require(
            saved.at("settings").at("graphics.width") == 1280,
            "Serialized document: " + saved.dump()
        );
        Require(saved.at("settings").at("profile.name") == "Default");
        Require(saved.at("settings").at("graphics.accent").at("green") == 20);

        width.Set(1920);
        profile.Set("Player");
        accent.Set(Color{ 255, 128, 64 });

        const auto result = Deserialize(registry, saved, codecs);

        Require(result.Succeeded());
        Require(result.RestoredCount == 3);
        Require(width.Get() == 1280);
        Require(profile.Get() == "Default");
        Require(accent.Get().Red == 10);
        Require(accent.Get().Green == 20);
        Require(accent.Get().Blue == 30);
    }

    void TestPartialRestorePreservesMissingSettings()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<int> height{ "graphics.height", 720 };

        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto heightRegistration = registry.Register(height);

        CodecRegistry codecs;
        width.Set(1920);
        height.Set(1080);

        const JsonValue document{
            { "version", 1 },
            { "settings", { { "graphics.width", 2560 } } }
        };

        const auto result = Deserialize(registry, document, codecs);

        Require(result.Succeeded());
        Require(result.RestoredCount == 1);
        Require(width.Get() == 2560);
        Require(height.Get() == 1080);
    }

    void TestUnknownSettingsCanBeRejectedOrIgnored()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        CodecRegistry codecs;
        const JsonValue document{
            { "version", 1 },
            {
                "settings",
                {
                    { "graphics.width", 1920 },
                    { "graphics.height", 1080 }
                }
            }
        };

        const auto rejected = Deserialize(registry, document, codecs);

        Require(rejected.Status == DeserializeStatus::UnknownSetting);
        Require(rejected.FailedIdentifier == "graphics.height");
        Require(width.Get() == 1280);

        const auto ignored = Deserialize(
            registry,
            document,
            codecs,
            DeserializeOptions{ true }
        );

        Require(ignored.Succeeded());
        Require(ignored.RestoredCount == 1);
        Require(width.Get() == 1920);
    }

    void TestInvalidDocumentsAndVersions()
    {
        Paramount::Registry registry;
        CodecRegistry codecs;

        const auto invalid = Deserialize(registry, JsonValue::array(), codecs);
        Require(invalid.Status == DeserializeStatus::InvalidDocument);

        const JsonValue unsupported{
            { "version", 2 },
            { "settings", JsonValue::object() }
        };

        const auto version = Deserialize(registry, unsupported, codecs);
        Require(version.Status == DeserializeStatus::UnsupportedVersion);
    }

    void TestCustomContainerCodec()
    {
        Paramount::Setting<std::vector<int>> values{
            "application.values",
            std::vector<int>{ 1, 2, 3 }
        };

        Paramount::Registry registry;
        auto registration = registry.Register(values);

        CodecRegistry codecs;
        const JsonValue document{
            { "version", 1 },
            { "settings", { { "application.values", JsonValue::array({ 7, 8 }) } } }
        };
        const auto missingCodec = Deserialize(registry, document, codecs);
        Require(missingCodec.Status == DeserializeStatus::MissingCodec);

        bool missingCodecThrown = false;

        try
        {
            static_cast<void>(Serialize(registry, codecs));
        }
        catch (const std::invalid_argument&)
        {
            missingCodecThrown = true;
        }

        Require(missingCodecThrown);

        codecs.RegisterDefault<std::vector<int>>();
        const JsonValue saved = Serialize(registry, codecs);
        Require(saved.at("settings").at("application.values") == JsonValue::array({ 1, 2, 3 }));

        values.Set(std::vector<int>{ 4, 5 });
        const auto result = Deserialize(registry, saved, codecs);

        Require(result.Succeeded());
        Require(values.Get() == std::vector<int>({ 1, 2, 3 }));
    }

    struct CopyOnlyValue
    {
        explicit CopyOnlyValue(int value)
            : Value{ value }
        {
        }

        CopyOnlyValue(const CopyOnlyValue&) = default;
        CopyOnlyValue& operator=(const CopyOnlyValue&) = default;
        CopyOnlyValue(CopyOnlyValue&&) = delete;
        CopyOnlyValue& operator=(CopyOnlyValue&&) = delete;

        int Value = 0;
    };

    void TestDecodeFailuresDoNotMutateRegistry()
    {
        Paramount::Setting<int> first{ "a.valid", 1 };
        Paramount::Setting<int> second{ "b.invalid", 2 };

        Paramount::Registry registry;
        auto firstRegistration = registry.Register(first);
        auto secondRegistration = registry.Register(second);

        CodecRegistry codecs;
        const JsonValue document{
            { "version", 1 },
            {
                "settings",
                {
                    { "a.valid", 10 },
                    { "b.invalid", JsonValue::object() }
                }
            }
        };

        const auto result = Deserialize(registry, document, codecs);

        Require(result.Status == DeserializeStatus::InvalidValue);
        Require(result.FailedIdentifier == "b.invalid");
        Require(first.Get() == 1);
        Require(second.Get() == 2);
    }

    void TestCopyOnlyCodec()
    {
        Paramount::Setting<CopyOnlyValue> setting{
            "application.copy_only",
            CopyOnlyValue{ 42 }
        };

        Paramount::Registry registry;
        auto registration = registry.Register(setting);

        CodecRegistry codecs;
        codecs.Register<CopyOnlyValue>(
            [](const CopyOnlyValue& value)
            {
                return JsonValue{ value.Value };
            },
            [](const JsonValue& value)
            {
                return CopyOnlyValue{ value.get<int>() };
            }
        );

        const JsonValue saved = Serialize(registry, codecs);
        setting.Set(CopyOnlyValue{ 84 });

        const auto result = Deserialize(registry, saved, codecs);

        Require(result.Succeeded());
        Require(setting.Get().Value == 42);
    }

    void TestValidationAndChangeCallbacks()
    {
        Paramount::Setting<int> volume{ "audio.volume", 50 };
        int changeCount = 0;

        volume.SetValidator(
            [](const int& value) -> std::optional<std::string>
            {
                if (value < 0 || value > 100)
                    return "Volume must be between 0 and 100.";

                return std::nullopt;
            }
        );
        volume.AddOnChanged(
            [&changeCount](const int&, const int&)
            {
                ++changeCount;
            }
        );

        Paramount::Registry registry;
        auto registration = registry.Register(volume);
        CodecRegistry codecs;

        const JsonValue accepted{
            { "version", 1 },
            { "settings", { { "audio.volume", 75 } } }
        };

        const auto result = Deserialize(registry, accepted, codecs);
        Require(result.Succeeded());
        Require(volume.Get() == 75);
        Require(changeCount == 1);

        const JsonValue rejected{
            { "version", 1 },
            { "settings", { { "audio.volume", 150 } } }
        };

        bool threw = false;

        try
        {
            static_cast<void>(Deserialize(registry, rejected, codecs));
        }
        catch (const std::invalid_argument&)
        {
            threw = true;
        }

        Require(threw);
        Require(volume.Get() == 75);
        Require(changeCount == 1);
    }
}

int main()
{
    try
    {
        TestRoundTripAndCustomCodec();
        TestPartialRestorePreservesMissingSettings();
        TestUnknownSettingsCanBeRejectedOrIgnored();
        TestInvalidDocumentsAndVersions();
        TestCustomContainerCodec();
        TestDecodeFailuresDoNotMutateRegistry();
        TestCopyOnlyCodec();
        TestValidationAndChangeCallbacks();
    }
    catch (const std::exception& exception)
    {
        std::cerr << exception.what() << '\n';
        return 1;
    }

    return 0;
}
