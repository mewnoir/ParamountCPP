#include <Paramount/paramount.h>

#include <cassert>
#include <stdexcept>
#include <string>
#include <utility>

namespace
{
    void TestTypedAndDynamicAccess()
    {
        Paramount::Setting<int> width{ "graphics.display.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        assert(width.Get() == 1280);
        assert(registry.Get<int>("graphics.display.width") == 1280);
        assert(!registry.Get<float>("graphics.display.width"));
        assert(registry.Set("graphics.display.width", std::any{ 1920 }));
        assert(width.Get() == 1920);
        assert(!registry.Set("graphics.display.width", std::any{ std::string{ "wide" } }));
        assert(!registry.Set("graphics.display.missing", std::any{ 1 }));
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

        assert(!volume.Set(50));
        assert(callbackCount == 0);
        assert(volume.Set(75));
        assert(callbackCount == 1);
        assert(previousValue == 50);
        assert(currentValue == 75);
        assert(volume.RemoveOnChanged(callbackId));
        assert(!volume.RemoveOnChanged(callbackId));
        assert(volume.Set(90));
        assert(callbackCount == 1);
        assert(volume.Reset());
        assert(volume.Get() == 50);
    }

    void TestRegistrationLifetime()
    {
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Registry firstRegistry;
        Paramount::Registry secondRegistry;

        auto firstRegistration = firstRegistry.Register(vsync);
        auto secondRegistration = secondRegistry.Register(vsync);

        assert(firstRegistry.Contains("graphics.vsync"));
        assert(secondRegistry.Contains("graphics.vsync"));

        firstRegistration.Reset();
        assert(!firstRegistry.Contains("graphics.vsync"));
        assert(secondRegistry.Contains("graphics.vsync"));

        Paramount::Registration survivingRegistration;
        {
            Paramount::Registry temporaryRegistry;
            survivingRegistration = temporaryRegistry.Register(vsync);
            assert(survivingRegistration.IsActive());
        }

        assert(!survivingRegistration.IsActive());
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

        assert(duplicateIdentifierRejected);

        bool duplicateObjectRejected = false;
        try
        {
            auto duplicate = registry.Register(first);
        }
        catch (const std::invalid_argument&)
        {
            duplicateObjectRejected = true;
        }

        assert(duplicateObjectRejected);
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
        assert(roots.size() == 3);
        assert(roots[0].Path == "audio");
        assert(roots[1].Path == "graphics");
        assert(roots[2].Path == "tools");

        const auto& graphics = roots[1];
        assert(graphics.HasMetadata);
        assert(graphics.Metadata.DisplayName == "Graphics");
        assert(graphics.Children.size() == 2);
        assert(graphics.Children[0].Path == "graphics.display");
        assert(graphics.Children[0].SettingIdentifiers.size() == 2);
        assert(graphics.Children[1].Path == "graphics.window");
        assert(graphics.Children[1].SettingIdentifiers.size() == 1);

        assert(registry.GetRootSettingIdentifiers().empty());
        assert(registry.RemoveCategory("tools.empty"));
        const auto updatedRoots = registry.GetCategories();
        assert(updatedRoots.size() == 2);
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
        assert(appliedValue == 0);
        assert(registry.Apply("graphics.width"));
        assert(appliedValue == 1920);

        width.Set(2560);
        registry.ApplyAll();
        assert(appliedValue == 2560);
        assert(!registry.Apply("graphics.missing"));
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

        assert(rejected);

        rejected = false;
        try
        {
            Paramount::Setting<int> invalid{ "graphics.display width", 1280 };
        }
        catch (const std::invalid_argument&)
        {
            rejected = true;
        }

        assert(rejected);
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
    TestIdentifierValidation();
    return 0;
}
