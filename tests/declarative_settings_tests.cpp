#include <Paramount/paramount.h>

#include <cassert>
#include <memory>
#include <stdexcept>
#include <string>

struct ThrowingMoveValue
{
    int Value = 0;
    static inline bool ThrowOnCopy = false;

    ThrowingMoveValue() = default;

    explicit ThrowingMoveValue(int value)
        : Value(value)
    {
    }

    ThrowingMoveValue(const ThrowingMoveValue& other)
        : Value(other.Value)
    {
        if (ThrowOnCopy)
            throw std::runtime_error{ "Copy construction failed." };
    }

    ThrowingMoveValue(ThrowingMoveValue&& other) noexcept(false)
        : Value(other.Value)
    {
        other.Value = -1;
    }

    ThrowingMoveValue& operator=(const ThrowingMoveValue&) = default;
    ThrowingMoveValue& operator=(ThrowingMoveValue&&) = default;
};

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

void VerifyMoveExceptionSafety()
{
    Paramount::Category parent;
    Paramount::Setting<ThrowingMoveValue> original{
        &parent,
        "Value",
        ThrowingMoveValue{ 7 }
    };

    ThrowingMoveValue::ThrowOnCopy = true;

    bool moveRejected = false;

    try
    {
        Paramount::Setting<ThrowingMoveValue> moved{ std::move(original) };
    }
    catch (const std::runtime_error&)
    {
        moveRejected = true;
    }

    ThrowingMoveValue::ThrowOnCopy = false;

    assert(moveRejected);
    assert(parent.GetChildren().size() == 1);
    assert(parent.GetChildren().front() == &original);
    assert(Paramount::FindSetting(parent, "Value") == &original);
    assert(original.Get().Value == 7);

    Paramount::Setting<ThrowingMoveValue> moved{ std::move(original) };

    assert(parent.GetChildren().size() == 1);
    assert(parent.GetChildren().front() == &moved);
    assert(Paramount::FindSetting(parent, "Value") == &moved);
    assert(moved.Get().Value == 7);
}

int main()
{
    VerifyMoveExceptionSafety();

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

    int changeCallbackCount = 0;
    first.Window.Height.OnChanged(
        [count = 0, &changeCallbackCount](const int&, const int&) mutable
        {
            changeCallbackCount = ++count;
        }
    );

    first.Window.Height.Set(721);
    first.Window.Height.Set(722);
    assert(changeCallbackCount == 2);

    int applyCallbackCount = 0;
    first.Window.Height.OnApply(
        [count = 0, &applyCallbackCount](const int&) mutable
        {
            applyCallbackCount = ++count;
        }
    );

    first.Window.Height.Apply();
    first.Window.Height.Apply();
    assert(applyCallbackCount == 2);

    int callbackMutationCount = 0;
    first.Window.Height.ClearOnChanged();
    first.Window.Height.OnChanged(
        [&first, &callbackMutationCount](const int&, const int&)
        {
            ++callbackMutationCount;
            first.Window.Height.ClearOnChanged();
            first.Window.Height.OnChanged(
                [&callbackMutationCount](const int&, const int&)
                {
                    callbackMutationCount += 10;
                }
            );
        }
    );

    first.Window.Height.Set(723);
    assert(callbackMutationCount == 1);

    first.Window.Height.Set(724);
    assert(callbackMutationCount == 11);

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
