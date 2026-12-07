#include <Paramount/adapters/json.h>

#include <cassert>
#include <string>

enum class GraphicsQuality
{
    Low,
    Medium,
    High
};

struct Color
{
    int Red = 0;
    int Green = 0;
    int Blue = 0;
};

struct UnregisteredType
{
    int Value = 0;
};

class MissingConverterSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(UnregisteredType, Value, UnregisteredType{});
};

class DuplicateRootSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, First, 1)
        .Named("duplicate");

    PARAMOUNT_SETTING(int, Second, 2)
        .Named("duplicate");
};

class DuplicateCategorySettingSettings : public Paramount::Settings
{
public:
    PARAMOUNT_CATEGORY(Graphics,
    {
        PARAMOUNT_SETTING(int, Quality, 1);
    });

    PARAMOUNT_SETTING(int, GraphicsValue, 2)
        .Named("Graphics");

    DuplicateCategorySettingSettings()
    {
        Graphics.SetSerializationName("Graphics");
    }
};

class DuplicateNestedSettings : public Paramount::Settings
{
public:
    PARAMOUNT_CATEGORY(Window,
    {
        PARAMOUNT_SETTING(int, Width, 1280)
            .Named("duplicate");

        PARAMOUNT_SETTING(int, Height, 720)
            .Named("duplicate");
    });
};

class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, AValue, 1)
        .Named("a_value");

    PARAMOUNT_SETTING(int, ZValue, 1)
        .Named("z_value")
        .Validate(
            [](const int& value)
            {
                return value >= 0;
            }
        );

    PARAMOUNT_SETTING(int, WindowWidth, 1280)
        .Named("window_width");

    PARAMOUNT_CATEGORY(Graphics,
    {
        PARAMOUNT_SETTING(GraphicsQuality, Quality, GraphicsQuality::High);
        PARAMOUNT_SETTING(Color, Accent, Color{});
    });
};

int main()
{
    using namespace Paramount::Adapters::Json;

    ApplicationSettings settings;
    CodecRegistry codecs;

    codecs.RegisterEnum<GraphicsQuality>({
        { GraphicsQuality::Low, "Low" },
        { GraphicsQuality::Medium, "Medium" },
        { GraphicsQuality::High, "High" }
    });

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

    settings.WindowWidth.Set(1920);
    settings.Graphics.Quality.Set(GraphicsQuality::Medium);
    settings.Graphics.Accent.Set(Color{ 10, 20, 30 });

    const JsonValue document = Serialize(settings, codecs);

    assert(document.at("version") == CurrentFormatVersion);
    assert(document.at("settings").at("window_width") == 1920);
    assert(document.at("settings").at("Graphics").at("Quality") == "Medium");
    assert(document.at("settings").at("Graphics").at("Accent").at("green") == 20);

    settings.WindowWidth.Set(2560);
    settings.Graphics.Quality.Set(GraphicsQuality::Low);
    settings.Graphics.Accent.Set(Color{ 1, 2, 3 });

    const DeserializeResult result = Deserialize(settings, document, codecs);

    assert(result.Succeeded());
    assert(result.RestoredCount == 5);
    assert(settings.AValue.Get() == 1);
    assert(settings.ZValue.Get() == 1);
    assert(settings.WindowWidth.Get() == 1920);
    assert(settings.Graphics.Quality.Get() == GraphicsQuality::Medium);
    assert(settings.Graphics.Accent.Get().Red == 10);
    assert(settings.Graphics.Accent.Get().Green == 20);
    assert(settings.Graphics.Accent.Get().Blue == 30);

    JsonValue malformedDocument = JsonValue::object();
    const DeserializeResult malformedResult = Deserialize(
        settings,
        malformedDocument,
        codecs
    );

    assert(malformedResult.Status == DeserializeStatus::InvalidDocument);

    JsonValue unsupportedVersionDocument = document;
    unsupportedVersionDocument["version"] = CurrentFormatVersion + 1;

    const DeserializeResult unsupportedVersionResult = Deserialize(
        settings,
        unsupportedVersionDocument,
        codecs
    );

    assert(unsupportedVersionResult.Status == DeserializeStatus::UnsupportedVersion);

    JsonValue unknownSettingDocument = document;
    unknownSettingDocument["settings"]["unknown_setting"] = 42;

    const DeserializeResult unknownSettingResult = Deserialize(
        settings,
        unknownSettingDocument,
        codecs
    );

    assert(unknownSettingResult.Status == DeserializeStatus::UnknownSetting);
    assert(unknownSettingResult.FailedPath == "unknown_setting");

    DeserializeOptions ignoreUnknownOptions;
    ignoreUnknownOptions.IgnoreUnknownSettings = true;

    const DeserializeResult ignoredUnknownResult = Deserialize(
        settings,
        unknownSettingDocument,
        codecs,
        ignoreUnknownOptions
    );

    assert(ignoredUnknownResult.Succeeded());
    assert(ignoredUnknownResult.RestoredCount == 5);

    JsonValue unknownEnumDocument = document;
    unknownEnumDocument["settings"]["Graphics"]["Quality"] = "Ultra";

    const DeserializeResult unknownEnumResult = Deserialize(
        settings,
        unknownEnumDocument,
        codecs
    );

    assert(unknownEnumResult.Status == DeserializeStatus::InvalidValue);
    assert(unknownEnumResult.FailedPath == "Graphics.Quality");

    JsonValue invalidColorDocument = document;
    invalidColorDocument["settings"]["Graphics"]["Accent"] = JsonValue::object();

    const DeserializeResult invalidColorResult = Deserialize(
        settings,
        invalidColorDocument,
        codecs
    );

    assert(invalidColorResult.Status == DeserializeStatus::InvalidValue);
    assert(invalidColorResult.FailedPath == "Graphics.Accent");

    ApplicationSettings invalidEnumSettings;
    invalidEnumSettings.Graphics.Quality.Set(
        static_cast<GraphicsQuality>(99)
    );

    bool invalidEnumSerializationRejected = false;

    try
    {
        Serialize(invalidEnumSettings, codecs);
    }
    catch (const std::invalid_argument&)
    {
        invalidEnumSerializationRejected = true;
    }

    assert(invalidEnumSerializationRejected);

    MissingConverterSettings missingConverterSettings;
    const JsonValue missingConverterDocument{
        { "version", CurrentFormatVersion },
        { "settings", { { "Value", 7 } } }
    };

    const DeserializeResult missingConverterResult = Deserialize(
        missingConverterSettings,
        missingConverterDocument,
        codecs
    );

    assert(missingConverterResult.Status == DeserializeStatus::MissingConverter);

    bool missingConverterSerializationRejected = false;

    try
    {
        Serialize(missingConverterSettings, codecs);
    }
    catch (const std::invalid_argument&)
    {
        missingConverterSerializationRejected = true;
    }

    assert(missingConverterSerializationRejected);

    settings.AValue.Set(5);

    JsonValue invalidDocument = document;
    invalidDocument["settings"]["a_value"] = 100;
    invalidDocument["settings"]["z_value"] = -1;

    const DeserializeResult rejectedResult = Deserialize(
        settings,
        invalidDocument,
        codecs
    );

    assert(!rejectedResult.Succeeded());
    assert(rejectedResult.Status == DeserializeStatus::InvalidValue);
    assert(rejectedResult.FailedPath == "z_value");
    assert(settings.AValue.Get() == 5);

    const JsonValue emptyDocument{
        { "version", CurrentFormatVersion },
        { "settings", JsonValue::object() }
    };

    auto verifyDuplicateSchema = [&](Paramount::Settings& duplicateSettings, const std::string& expectedPath)
    {
        bool serializationRejected = false;

        try
        {
            Serialize(duplicateSettings, codecs);
        }
        catch (const std::invalid_argument&)
        {
            serializationRejected = true;
        }

        assert(serializationRejected);

        const DeserializeResult duplicateResult = Deserialize(
            duplicateSettings,
            emptyDocument,
            codecs
        );

        assert(!duplicateResult.Succeeded());
        assert(duplicateResult.Status == DeserializeStatus::InvalidSettingsSchema);
        assert(duplicateResult.FailedPath == expectedPath);
    };

    DuplicateRootSettings duplicateRootSettings;
    verifyDuplicateSchema(duplicateRootSettings, "duplicate");

    DuplicateCategorySettingSettings duplicateCategorySettingSettings;
    verifyDuplicateSchema(duplicateCategorySettingSettings, "Graphics");

    DuplicateNestedSettings duplicateNestedSettings;
    verifyDuplicateSchema(duplicateNestedSettings, "Window.duplicate");

    return 0;
}
