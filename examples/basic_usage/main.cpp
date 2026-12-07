#include <Paramount/paramount.h>

#include <cassert>
#include <string>

namespace
{
    void HandleWindowWidthChanged(const int& previous, const int& current)
    {
        (void)previous;
        (void)current;
    }
}

class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, WindowWidth, 1280)
        .Validate(
            [](const int& width)
            {
                return width >= 640 && width <= 7680;
            }
        )
        .OnChanged(&HandleWindowWidthChanged);

    PARAMOUNT_SETTING(bool, VSync, true);

    PARAMOUNT_CATEGORY(Window,
    {
        PARAMOUNT_SETTING(int, Width, 1280);
        PARAMOUNT_SETTING(int, Height, 720);
    });

    PARAMOUNT_CATEGORY(Graphics,
    {
        PARAMOUNT_SETTING(float, Gamma, 2.2f);
        PARAMOUNT_SETTING(double, Exposure, 1.0);
    });

    PARAMOUNT_SETTING(std::string, ProfileName, "Default");
};

int main()
{
    ApplicationSettings settings;

    int appliedWidth = 0;
    settings.WindowWidth.OnApply(
        [&appliedWidth](const int& width)
        {
            appliedWidth = width;
        }
    );

    assert(settings.WindowWidth.Set(1920));
    assert(!settings.WindowWidth.Set(320));
    assert(settings.Window.Width.Set(2560));
    assert(settings.ProfileName.Set("Developer"));

    settings.WindowWidth.Apply();
    assert(appliedWidth == 1920);

    Paramount::SettingBase* width = Paramount::FindSetting(settings, "Window.Width");
    assert(width != nullptr);
    assert(width->GetValueType() == typeid(int));

    return 0;
}
