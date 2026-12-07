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
    assert(result.RestoredCount == 3);
    assert(settings.WindowWidth.Get() == 1920);
    assert(settings.Graphics.Quality.Get() == GraphicsQuality::Medium);
    assert(settings.Graphics.Accent.Get().Red == 10);
    assert(settings.Graphics.Accent.Get().Green == 20);
    assert(settings.Graphics.Accent.Get().Blue == 30);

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

    return 0;
}
