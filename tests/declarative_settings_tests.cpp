#include <Paramount/paramount.h>

#include <cassert>
#include <memory>
#include <string>

enum class Quality
{
    Low,
    Medium,
    High
};

class ApplicationSettings : public Paramount::Settings
{
public:
    PARAMOUNT_SETTING(int, WindowWidth, 1280)
        .OnChanged(this, &ApplicationSettings::HandleWidthChanged);

    PARAMOUNT_SETTING(bool, VSync, true)
        .Validate(
            [](bool value)
            {
                return value;
            }
        );

    PARAMOUNT_CATEGORY(Window,
    {
        PARAMOUNT_SETTING(int, Width, 1280);
        PARAMOUNT_SETTING(int, Height, 720);

        PARAMOUNT_CATEGORY(Advanced,
        {
            PARAMOUNT_SETTING(float, Scale, 1.0f);
        });
    });

    PARAMOUNT_CATEGORY(Graphics,
    {
        PARAMOUNT_SETTING(Quality, QualityLevel, Quality::High);
        PARAMOUNT_SETTING(double, Exposure, 1.0);
    });

    void HandleWidthChanged(const int& previous, const int& current)
    {
        LastWidthChange = current - previous;
    }

    int LastWidthChange = 0;
};

int main()
{
    ApplicationSettings first;
    ApplicationSettings second;

    assert(first.WindowWidth.Get() == 1280);
    assert(first.Window.Width.Get() == 1280);
    assert(first.Window.Advanced.Scale.Get() == 1.0f);
    assert(first.Graphics.QualityLevel.Get() == Quality::High);
    assert(first.VSync.Get());
    assert(!first.VSync.Set(false));
    assert(first.VSync.Get());

    bool emptyCallbackRejected = false;

    try
    {
        first.WindowWidth.OnChanged(
            Paramount::Setting<int>::ChangeCallback{}
        );
    }
    catch (const std::invalid_argument&)
    {
        emptyCallbackRejected = true;
    }

    assert(emptyCallbackRejected);

    bool emptyRvalueCallbackRejected = false;

    try
    {
        Paramount::Setting<int> temporary{ nullptr, "Temporary", 0 };
        std::move(temporary).OnApply(
            Paramount::Setting<int>::ApplyCallback{}
        );
    }
    catch (const std::invalid_argument&)
    {
        emptyRvalueCallbackRejected = true;
    }

    assert(emptyRvalueCallbackRejected);

    bool rejectedAssignment = false;

    try
    {
        first.VSync = false;
    }
    catch (const std::invalid_argument&)
    {
        rejectedAssignment = true;
    }

    assert(rejectedAssignment);
    assert(first.VSync.Get());

    first.WindowWidth.Set(1920);
    assert(first.WindowWidth.Get() == 1920);
    assert(first.LastWidthChange == 640);
    assert(second.WindowWidth.Get() == 1280);

    first.Window.Width = 2560;
    assert(first.Window.Width.Get() == 2560);
    assert(first.Window.Width.IsModified());
    assert(first.Window.Width.IsDirty());

    first.Window.Width.MarkSaved();
    assert(!first.Window.Width.IsDirty());

    first.Window.Width.Reset();
    assert(first.Window.Width.Get() == 1280);
    assert(!first.Window.Width.IsModified());

    Paramount::SettingBase* width = Paramount::FindSetting(first, "Window.Width");
    assert(width != nullptr);
    assert(width->GetValueType() == typeid(int));
    assert(std::any_cast<int>(width->GetValue()) == 1280);

    assert(Paramount::FindSetting(first, "Graphics.Exposure") != nullptr);
    assert(Paramount::FindSetting(first, "Window.Advanced.Scale") != nullptr);
    assert(Paramount::FindSetting(first, "Window.Missing") == nullptr);

    std::unique_ptr<Paramount::Setting<int>> detachedRootSetting;
    std::unique_ptr<Paramount::Setting<int>> detachedNestedSetting;

    {
        ApplicationSettings settings;

        detachedRootSetting = std::make_unique<Paramount::Setting<int>>(
            std::move(settings.WindowWidth)
        );
        detachedNestedSetting = std::make_unique<Paramount::Setting<int>>(
            std::move(settings.Window.Width)
        );
    }

    assert(detachedRootSetting->Get() == 1280);
    assert(detachedNestedSetting->Get() == 1280);

    detachedRootSetting.reset();
    detachedNestedSetting.reset();

    return 0;
}
