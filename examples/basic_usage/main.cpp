#include <Paramount/paramount.h>

#include <any>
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

    auto widthRegistration = registry.Register(ApplicationSettings::WindowWidth);
    auto vsyncRegistration = registry.Register(ApplicationSettings::VSync);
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
    preferences.ProfileName.Set("Developer");
    preferences.UiScale.Set(125);

    if (registry.Get<int>("window.width") != 1920)
        return 1;

    if (registry.Get<std::string>("profile.name") != "Developer")
        return 2;

    if (!registry.Set("graphics.vsync", std::any{ false }))
        return 3;

    registry.ApplyAll();

    if (appliedWidth != 1920 || appliedVSync)
        return 4;

    if (preferences.ProfileName.Get() != "Developer")
        return 5;

    if (preferences.UiScale.Get() != 125)
        return 6;

    return 0;
}
