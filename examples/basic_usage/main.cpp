#include <Paramount/paramount.h>

#include <any>
#include <optional>
#include <string>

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

    Paramount::Setting<int>& GetAutosaveInterval()
    {
        static Paramount::Setting<int> setting{
            "application.autosave_interval",
            300
        };

        return setting;
    }
}

class UserPreferences
{
public:
    Paramount::Setting<std::string> ProfileName{
        "profile.name",
        "Default"
    };

    Paramount::Setting<int> UiScale{
        "interface.scale",
        100
    };
};

int main()
{
    UserPreferences preferences;
    Paramount::Registry registry;

    ApplicationSettings::WindowWidth.SetValidator(
        [](const int& width) -> std::optional<std::string>
        {
            if (width < 640 || width > 7680)
                return "Window width must be between 640 and 7680.";

            return std::nullopt;
        }
    );

    auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
    auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);
    auto autosaveRegistration = registry.Register(ApplicationSettings::GetAutosaveInterval());
    auto profileRegistration = registry.Register(preferences.ProfileName);
    auto scaleRegistration = registry.Register(preferences.UiScale);

    int appliedWidth = 0;
    bool appliedVSync = false;

    ApplicationSettings::WindowWidth.AddOnApply(
        [&](const int& value)
        {
            appliedWidth = value;
        }
    );

    ApplicationSettings::VSync.AddOnApply(
        [&](const bool& value)
        {
            appliedVSync = value;
        }
    );

    ApplicationSettings::WindowWidth.Set(1920);
    ApplicationSettings::GetAutosaveInterval().Set(600);
    preferences.ProfileName.Set("Developer");
    preferences.UiScale.Set(125);

    if (registry.Get<int>("window.width") != 1920)
        return 1;

    if (registry.Get<std::string>("profile.name") != "Developer")
        return 2;

    if (registry.Get<int>("application.autosave_interval") != 600)
        return 3;

    if (!registry.Set("graphics.vsync", std::any{ false }))
        return 4;

    bool invalidWidthRejected = false;
    try
    {
        registry.Set("window.width", std::any{ 320 });
    }
    catch (const std::invalid_argument&)
    {
        invalidWidthRejected = true;
    }

    if (!invalidWidthRejected || ApplicationSettings::WindowWidth.Get() != 1920)
        return 5;

    const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();

    ApplicationSettings::WindowWidth.Set(2560);
    preferences.ProfileName.Set("Temporary");

    for (const auto& entry : snapshot.Entries)
    {
        if (!registry.RestoreValue(entry))
            return 6;
    }

    if (ApplicationSettings::WindowWidth.Get() != 1920)
        return 7;

    if (preferences.ProfileName.Get() != "Developer")
        return 8;

    registry.ApplyAll();

    if (appliedWidth != 1920 || appliedVSync)
        return 9;

    if (preferences.ProfileName.Get() != "Developer")
        return 10;

    if (preferences.UiScale.Get() != 125)
        return 11;

    return 0;
}
