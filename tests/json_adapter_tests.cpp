#include <Paramount/adapters/json.h>

#include <optional>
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

    void Require(bool condition)
    {
        if (!condition)
            throw std::runtime_error{ "A ParamountCPP JSON adapter test assertion failed." };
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
        Require(saved.at("settings").at("graphics.width") == 1280);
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
    TestRoundTripAndCustomCodec();
    TestPartialRestorePreservesMissingSettings();
    TestUnknownSettingsCanBeRejectedOrIgnored();
    TestInvalidDocumentsAndVersions();
    TestCustomContainerCodec();
    TestValidationAndChangeCallbacks();

    return 0;
}
