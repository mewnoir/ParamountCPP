#include <Paramount/paramount.h>

#include <any>
#include <any>
#include <stdexcept>
#include <string>
#include <stdexcept>
#include <utility>

namespace
{
    void Require(bool condition)
    {
        if (!condition)
            throw std::runtime_error{ "A ParamountCPP test assertion failed." };
    }

    void TestTypedAndDynamicAccess()
    {
        Paramount::Setting<int> width{ "graphics.display.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        Require(width.Get() == 1280);
        Require(registry.Get<int>("graphics.display.width") == 1280);
        Require(!registry.Get<float>("graphics.display.width"));
        Require(registry.Set("graphics.display.width", std::any{ 1920 }));
        Require(width.Get() == 1920);
        Require(!registry.Set("graphics.display.width", std::any{ std::string{ "wide" } }));
        Require(!registry.Set("graphics.display.missing", std::any{ 1 }));
    }

    void TestChangeCallbacks()
    {
        Paramount::Setting<int> volume{ "audio.volume", 50 };
        int callbackCount = 0;
        int previousValue = 0;
        int currentValue = 0;

        const auto callbackId = volume.AddOnChanged(
            [&](const int& previous, const int& current)
            {
                ++callbackCount;
                previousValue = previous;
                currentValue = current;
            }
        );

        Require(!volume.Set(50));
        Require(callbackCount == 0);
        Require(volume.Set(75));
        Require(callbackCount == 1);
        Require(previousValue == 50);
        Require(currentValue == 75);
        Require(volume.RemoveOnChanged(callbackId));
        Require(!volume.RemoveOnChanged(callbackId));
        Require(volume.Set(90));
        Require(callbackCount == 1);
        Require(volume.Reset());
        Require(volume.Get() == 50);
    }

    void TestRegistrationLifetime()
    {
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Registry firstRegistry;
        Paramount::Registry secondRegistry;

        auto firstRegistration = firstRegistry.Register(vsync);
        auto secondRegistration = secondRegistry.Register(vsync);

        Require(firstRegistry.Contains("graphics.vsync"));
        Require(secondRegistry.Contains("graphics.vsync"));

        firstRegistration.Reset();
        Require(!firstRegistry.Contains("graphics.vsync"));
        Require(secondRegistry.Contains("graphics.vsync"));

        Paramount::Registration survivingRegistration;
        {
            Paramount::Registry temporaryRegistry;
            survivingRegistration = temporaryRegistry.Register(vsync);
            Require(survivingRegistration.IsActive());
        }

        Require(!survivingRegistration.IsActive());
        survivingRegistration.Reset();
    }

    void TestDuplicateRegistration()
    {
        Paramount::Setting<int> first{ "window.width", 1280 };
        Paramount::Setting<int> duplicateIdentifier{ "window.width", 1920 };
        Paramount::Registry registry;

        auto registration = registry.Register(first);

        bool duplicateIdentifierRejected = false;
        try
        {
            auto duplicate = registry.Register(duplicateIdentifier);
        }
        catch (const std::invalid_argument&)
        {
            duplicateIdentifierRejected = true;
        }

        Require(duplicateIdentifierRejected);

        bool duplicateObjectRejected = false;
        try
        {
            auto duplicate = registry.Register(first);
        }
        catch (const std::invalid_argument&)
        {
            duplicateObjectRejected = true;
        }

        Require(duplicateObjectRejected);
    }

    void TestCategoryEnumeration()
    {
        Paramount::Setting<int> width{ "graphics.display.width", 1280 };
        Paramount::Setting<bool> fullscreen{ "graphics.display.fullscreen", false };
        Paramount::Setting<int> masterVolume{ "audio.master_volume", 80 };
        Paramount::Setting<int> windowMode{ "window_mode", 1, "graphics.window" };

        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto fullscreenRegistration = registry.Register(fullscreen);
        auto volumeRegistration = registry.Register(masterVolume);
        auto modeRegistration = registry.Register(windowMode);

        registry.SetCategoryMetadata(
            "graphics",
            Paramount::CategoryMetadata{ "Graphics", "Rendering and display settings", 2 }
        );
        registry.SetCategoryMetadata(
            "audio",
            Paramount::CategoryMetadata{ "Audio", "Sound settings", 1 }
        );
        registry.SetCategoryMetadata(
            "tools.empty",
            Paramount::CategoryMetadata{ "Empty", "An intentionally empty category", std::nullopt }
        );

        const auto roots = registry.GetCategories();
        Require(roots.size() == 3);
        Require(roots[0].Path == "audio");
        Require(roots[1].Path == "graphics");
        Require(roots[2].Path == "tools");

        const auto& graphics = roots[1];
        Require(graphics.HasMetadata);
        Require(graphics.Metadata.DisplayName == "Graphics");
        Require(graphics.Children.size() == 2);
        Require(graphics.Children[0].Path == "graphics.display");
        Require(graphics.Children[0].SettingIdentifiers.size() == 2);
        Require(graphics.Children[1].Path == "graphics.window");
        Require(graphics.Children[1].SettingIdentifiers.size() == 1);

        Require(registry.GetRootSettingIdentifiers().empty());
        Require(registry.RemoveCategory("tools.empty"));
        const auto updatedRoots = registry.GetCategories();
        Require(updatedRoots.size() == 2);
    }


    void TestExplicitApplication()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        int appliedValue = 0;
        width.AddOnApply(
            [&](const int& value)
            {
                appliedValue = value;
            }
        );

        width.Set(1920);
        Require(appliedValue == 0);
        Require(registry.Apply("graphics.width"));
        Require(appliedValue == 1920);

        width.Set(2560);
        registry.ApplyAll();
        Require(appliedValue == 2560);
        Require(!registry.Apply("graphics.missing"));
    }


    void TestBulkApplicationAfterUnregistration()
    {
        Paramount::Setting<int> first{ "a.first", 1 };
        Paramount::Setting<int> second{ "b.second", 2 };
        Paramount::Setting<int> replacement{ "b.second", 3 };
        Paramount::Registry registry;

        auto secondRegistration = registry.Register(second);
        auto firstRegistration = registry.Register(first);
        Paramount::Registration replacementRegistration;

        int secondApplyCount = 0;
        int replacementApplyCount = 0;

        second.AddOnApply(
            [&](const int&)
            {
                ++secondApplyCount;
            }
        );
        replacement.AddOnApply(
            [&](const int&)
            {
                ++replacementApplyCount;
            }
        );

        first.AddOnApply(
            [&](const int&)
            {
                secondRegistration.Reset();
                replacementRegistration = registry.Register(replacement);
            }
        );

        registry.ApplyAll();
        Require(secondApplyCount == 0);
        Require(replacementApplyCount == 0);
        Require(registry.Contains("b.second"));
    }

    void TestAutomaticCategoryLifetime()
    {
        Paramount::Setting<int> temporary{ "temporary.group.value", 1 };
        Paramount::Registry registry;

        {
            auto registration = registry.Register(temporary);
            Require(registry.GetCategories().size() == 1);
        }

        Require(registry.GetCategories().empty());
    }

    void TestIdentifierValidation()
    {
        bool rejected = false;

        try
        {
            Paramount::Setting<int> invalid{ "graphics..width", 1280 };
        }
        catch (const std::invalid_argument&)
        {
            rejected = true;
        }

        Require(rejected);

        rejected = false;
        try
        {
            Paramount::Setting<int> invalid{ "graphics.display width", 1280 };
        }
        catch (const std::invalid_argument&)
        {
            rejected = true;
        }

        Require(rejected);
    }
}

int main()
{
    TestTypedAndDynamicAccess();
    TestChangeCallbacks();
    TestRegistrationLifetime();
    TestDuplicateRegistration();
    TestCategoryEnumeration();
    TestExplicitApplication();
    TestBulkApplicationAfterUnregistration();
    TestAutomaticCategoryLifetime();
    TestIdentifierValidation();
    return 0;
}
