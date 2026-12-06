#include <Paramount/paramount.h>

#include <any>
#include <cstdint>
#include <functional>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace
{
    void Require(bool condition)
    {
        if (!condition)
            throw std::runtime_error{ "A ParamountCPP test assertion failed." };
    }

    template <typename Function>
    void RequireThrows(Function&& function)
    {
        bool threw = false;

        try
        {
            function();
        }
        catch (const std::exception&)
        {
            threw = true;
        }

        Require(threw);
    }

    const Paramount::CategoryNode* FindCategory(
        const std::vector<Paramount::CategoryNode>& categories,
        const std::string& path
    )
    {
        for (const auto& category : categories)
        {
            if (category.Path == path)
                return &category;

            if (const auto* child = FindCategory(category.Children, path))
                return child;
        }

        return nullptr;
    }

    void TestTypedAndDynamicAccess()
    {
        Paramount::Setting<int> width{ "graphics.display.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        Require(width.Get() == 1280);
        Require(width.GetDefault() == 1280);
        Require(registry.Contains("graphics.display.width"));
        Require(registry.Get<int>("graphics.display.width") == 1280);
        Require(!registry.Get<float>("graphics.display.width"));
        Require(!registry.Get<int>("graphics.display.missing"));

        Require(registry.Set("graphics.display.width", std::any{ 1920 }));
        Require(width.Get() == 1920);
        Require(registry.Set("graphics.display.width", std::any{ 1920 }));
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
        Require(!volume.Reset());
    }

    void TestChangeCallbackReentrancy()
    {
        Paramount::Setting<int> value{ "callbacks.reentrant", 0 };
        std::vector<std::string> calls;
        bool nestedChangeStarted = false;

        value.AddOnChanged(
            [&](const int& previous, const int& current)
            {
                calls.push_back(
                    "first:" + std::to_string(previous) + ">" + std::to_string(current)
                );

                if (!nestedChangeStarted)
                {
                    nestedChangeStarted = true;
                    Require(value.Set(2));
                }
            }
        );

        value.AddOnChanged(
            [&](const int& previous, const int& current)
            {
                calls.push_back(
                    "second:" + std::to_string(previous) + ">" + std::to_string(current)
                );
            }
        );

        Require(value.Set(1));
        Require(value.Get() == 2);
        Require(calls.size() == 4);
        Require(calls[0] == "first:0>1");
        Require(calls[1] == "first:1>2");
        Require(calls[2] == "second:1>2");
        Require(calls[3] == "second:0>1");
    }

    void TestChangeCallbackSnapshot()
    {
        Paramount::Setting<int> value{ "callbacks.snapshot", 0 };
        std::vector<std::string> calls;
        std::uint64_t secondCallbackId = 0;
        bool callbacksChanged = false;

        value.AddOnChanged(
            [&](const int&, const int&)
            {
                calls.emplace_back("first");

                if (callbacksChanged)
                    return;

                callbacksChanged = true;
                Require(value.RemoveOnChanged(secondCallbackId));
                value.AddOnChanged(
                    [&](const int&, const int&)
                    {
                        calls.emplace_back("third");
                    }
                );
            }
        );

        secondCallbackId = value.AddOnChanged(
            [&](const int&, const int&)
            {
                calls.emplace_back("second");
            }
        );

        Require(value.Set(1));
        Require(calls.size() == 2);
        Require(calls[0] == "first");
        Require(calls[1] == "second");

        calls.clear();
        Require(value.Set(2));
        Require(calls.size() == 2);
        Require(calls[0] == "first");
        Require(calls[1] == "third");
    }

    void TestCallbackExceptions()
    {
        Paramount::Setting<int> value{ "callbacks.exceptions", 0 };
        int laterCallbackCount = 0;

        const auto throwingCallbackId = value.AddOnChanged(
            [](const int&, const int&)
            {
                throw std::runtime_error{ "Expected callback failure." };
            }
        );

        value.AddOnChanged(
            [&](const int&, const int&)
            {
                ++laterCallbackCount;
            }
        );

        RequireThrows([&] { value.Set(5); });
        Require(value.Get() == 5);
        Require(laterCallbackCount == 0);
        Require(value.RemoveOnChanged(throwingCallbackId));
        Require(value.Set(6));
        Require(laterCallbackCount == 1);

        Paramount::Setting<int> applyValue{ "callbacks.apply_exception", 3 };
        int laterApplyCount = 0;

        applyValue.AddOnApply(
            [](const int&)
            {
                throw std::runtime_error{ "Expected apply failure." };
            }
        );
        applyValue.AddOnApply(
            [&](const int&)
            {
                ++laterApplyCount;
            }
        );

        RequireThrows([&] { applyValue.Apply(); });
        Require(laterApplyCount == 0);
    }

    void TestApplyCallbacks()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        int appliedValue = 0;
        int applyCount = 0;

        const auto callbackId = width.AddOnApply(
            [&](const int& value)
            {
                appliedValue = value;
                ++applyCount;
            }
        );

        width.Set(1920);
        Require(appliedValue == 0);
        width.Apply();
        Require(appliedValue == 1920);
        Require(applyCount == 1);

        Require(width.RemoveOnApply(callbackId));
        Require(!width.RemoveOnApply(callbackId));
        width.Set(2560);
        width.Apply();
        Require(appliedValue == 1920);
        Require(applyCount == 1);
    }

    void TestApplyCallbackSnapshot()
    {
        Paramount::Setting<int> value{ "callbacks.apply", 7 };
        std::vector<int> calls;
        std::uint64_t secondCallbackId = 0;
        bool callbacksChanged = false;

        value.AddOnApply(
            [&](const int& current)
            {
                calls.push_back(current);

                if (callbacksChanged)
                    return;

                callbacksChanged = true;
                Require(value.RemoveOnApply(secondCallbackId));
                value.AddOnApply(
                    [&](const int& next)
                    {
                        calls.push_back(next * 10);
                    }
                );
            }
        );

        secondCallbackId = value.AddOnApply(
            [&](const int& current)
            {
                calls.push_back(current * 2);
            }
        );

        value.Apply();
        Require(calls.size() == 2);
        Require(calls[0] == 7);
        Require(calls[1] == 14);

        calls.clear();
        value.Apply();
        Require(calls.size() == 2);
        Require(calls[0] == 7);
        Require(calls[1] == 70);
    }

    void TestEmptyCallbacksAreRejected()
    {
        Paramount::Setting<int> value{ "callbacks.empty", 0 };
        RequireThrows(
            [&]
            {
                value.AddOnChanged(Paramount::Setting<int>::ChangeCallback{});
            }
        );
        RequireThrows(
            [&]
            {
                value.AddOnApply(Paramount::Setting<int>::ApplyCallback{});
            }
        );
    }

    void TestRegistrationLifetime()
    {
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Registry firstRegistry;
        Paramount::Registry secondRegistry;

        auto firstRegistration = firstRegistry.Register(vsync);
        auto secondRegistration = secondRegistry.Register(vsync);

        Require(firstRegistration.IsActive());
        Require(secondRegistration.IsActive());
        Require(firstRegistry.Contains("graphics.vsync"));
        Require(secondRegistry.Contains("graphics.vsync"));

        firstRegistration.Reset();
        Require(!firstRegistration.IsActive());
        Require(!firstRegistry.Contains("graphics.vsync"));
        Require(secondRegistry.Contains("graphics.vsync"));

        firstRegistration.Reset();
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

    void TestRegistrationMoveSemantics()
    {
        static_assert(!std::is_copy_constructible_v<Paramount::Registration>);
        static_assert(!std::is_copy_assignable_v<Paramount::Registration>);
        static_assert(std::is_nothrow_move_constructible_v<Paramount::Registration>);
        static_assert(std::is_nothrow_move_assignable_v<Paramount::Registration>);

        Paramount::Setting<int> first{ "registration.first", 1 };
        Paramount::Setting<int> second{ "registration.second", 2 };
        Paramount::Registry registry;

        auto firstRegistration = registry.Register(first);
        auto secondRegistration = registry.Register(second);

        Paramount::Registration movedRegistration{ std::move(firstRegistration) };
        Require(!firstRegistration.IsActive());
        Require(movedRegistration.IsActive());
        Require(registry.Contains("registration.first"));

        movedRegistration = std::move(movedRegistration);
        Require(movedRegistration.IsActive());

        movedRegistration = std::move(secondRegistration);
        Require(!secondRegistration.IsActive());
        Require(movedRegistration.IsActive());
        Require(!registry.Contains("registration.first"));
        Require(registry.Contains("registration.second"));

        Paramount::Registration emptyRegistration;
        movedRegistration = std::move(emptyRegistration);
        Require(!movedRegistration.IsActive());
        Require(!registry.Contains("registration.second"));
    }

    void TestMonotonicIdentifierExhaustion()
    {
        Paramount::Detail::RegistryState state;
        state.NextRegistrationId = std::numeric_limits<std::uint64_t>::max();

        Require(state.AllocateRegistrationId() == std::numeric_limits<std::uint64_t>::max());
        Require(state.NextRegistrationId == 0);
        RequireThrows([&] { state.AllocateRegistrationId(); });
        Require(state.NextRegistrationId == 0);

        std::uint64_t nextCallbackId = std::numeric_limits<std::uint64_t>::max();
        Require(
            Paramount::Detail::AllocateMonotonicId(
                nextCallbackId,
                "Callback identifiers are exhausted."
            ) == std::numeric_limits<std::uint64_t>::max()
        );
        Require(nextCallbackId == 0);
        RequireThrows(
            [&]
            {
                Paramount::Detail::AllocateMonotonicId(
                    nextCallbackId,
                    "Callback identifiers are exhausted."
                );
            }
        );
        Require(nextCallbackId == 0);
    }

    void TestDuplicateRegistration()
    {
        Paramount::Setting<int> first{ "window.width", 1280 };
        Paramount::Setting<int> duplicateIdentifier{ "window.width", 1920 };
        Paramount::Registry registry;

        auto registration = registry.Register(first);
        RequireThrows([&] { auto duplicate = registry.Register(duplicateIdentifier); });
        RequireThrows([&] { auto duplicate = registry.Register(first); });
        Require(registry.GetSettingIdentifiers().size() == 1);
    }

    void TestCategoryEnumeration()
    {
        Paramount::Setting<int> width{ "graphics.display.width", 1280 };
        Paramount::Setting<bool> fullscreen{ "graphics.display.fullscreen", false };
        Paramount::Setting<int> masterVolume{ "audio.master_volume", 80 };
        Paramount::Setting<int> windowMode{ "window_mode", 1, "graphics.window" };
        Paramount::Setting<int> rootSetting{ "language", 0 };

        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto fullscreenRegistration = registry.Register(fullscreen);
        auto volumeRegistration = registry.Register(masterVolume);
        auto modeRegistration = registry.Register(windowMode);
        auto rootRegistration = registry.Register(rootSetting);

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

        const auto* graphics = FindCategory(roots, "graphics");
        Require(graphics != nullptr);
        Require(graphics->HasMetadata);
        Require(graphics->Metadata.DisplayName == "Graphics");
        Require(graphics->Children.size() == 2);
        Require(graphics->Children[0].Path == "graphics.display");
        Require(graphics->Children[0].SettingIdentifiers.size() == 2);
        Require(graphics->Children[1].Path == "graphics.window");
        Require(graphics->Children[1].SettingIdentifiers.size() == 1);

        Require(registry.GetRootSettingIdentifiers().size() == 1);
        Require(registry.GetRootSettingIdentifiers()[0] == "language");
        Require(registry.GetSettingIdentifiers().size() == 5);

        Require(registry.RemoveCategory("tools.empty"));
        Require(registry.GetCategories().size() == 2);
    }

    void TestCategoryMetadataIsRegistryScoped()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry firstRegistry;
        Paramount::Registry secondRegistry;

        auto firstRegistration = firstRegistry.Register(width);
        auto secondRegistration = secondRegistry.Register(width);

        firstRegistry.SetCategoryMetadata(
            "graphics",
            Paramount::CategoryMetadata{ "Display", "First registry metadata", 1 }
        );
        secondRegistry.SetCategoryMetadata(
            "graphics",
            Paramount::CategoryMetadata{ "Rendering", "Second registry metadata", 9 }
        );

        const auto firstCategories = firstRegistry.GetCategories();
        const auto secondCategories = secondRegistry.GetCategories();
        const auto* firstGraphics = FindCategory(firstCategories, "graphics");
        const auto* secondGraphics = FindCategory(secondCategories, "graphics");

        Require(firstGraphics != nullptr);
        Require(secondGraphics != nullptr);
        Require(firstGraphics->Metadata.DisplayName == "Display");
        Require(firstGraphics->Metadata.Description == "First registry metadata");
        Require(firstGraphics->Metadata.Order == 1);
        Require(secondGraphics->Metadata.DisplayName == "Rendering");
        Require(secondGraphics->Metadata.Description == "Second registry metadata");
        Require(secondGraphics->Metadata.Order == 9);

        Require(firstRegistry.RemoveCategory("graphics"));
        const auto updatedFirstCategories = firstRegistry.GetCategories();
        const auto* updatedFirstGraphics = FindCategory(updatedFirstCategories, "graphics");

        Require(updatedFirstGraphics != nullptr);
        Require(!updatedFirstGraphics->HasMetadata);
        Require(secondRegistry.GetCategories()[0].Metadata.DisplayName == "Rendering");
    }

    void TestExplicitApplication()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        int appliedValue = 0;
        width.AddOnApply([&](const int& value) { appliedValue = value; });

        width.Set(1920);
        Require(appliedValue == 0);
        Require(registry.Apply("graphics.width"));
        Require(appliedValue == 1920);

        width.Set(2560);
        registry.ApplyAll();
        Require(appliedValue == 2560);
        Require(!registry.Apply("graphics.missing"));
    }

    void TestRegistryOperationsFinishAfterReentrantUnregistration()
    {
        Paramount::Setting<int> changedValue{ "registry.changed", 1 };
        Paramount::Setting<int> appliedValue{ "registry.applied", 2 };
        Paramount::Setting<int> restoredValue{ "registry.restored", 3 };
        Paramount::Setting<int> snapshotValue{ "registry.snapshot", 4 };
        Paramount::Registry registry;

        auto changedRegistration = registry.Register(changedValue);
        auto appliedRegistration = registry.Register(appliedValue);
        auto restoredRegistration = registry.Register(restoredValue);
        auto snapshotRegistration = registry.Register(snapshotValue);

        changedValue.AddOnChanged(
            [&](const int&, const int&)
            {
                changedRegistration.Reset();
            }
        );
        appliedValue.AddOnApply(
            [&](const int&)
            {
                appliedRegistration.Reset();
            }
        );
        restoredValue.AddOnChanged(
            [&](const int&, const int&)
            {
                restoredRegistration.Reset();
            }
        );
        snapshotValue.AddOnChanged(
            [&](const int&, const int&)
            {
                snapshotRegistration.Reset();
            }
        );

        Require(registry.Set("registry.changed", std::any{ 10 }));
        Require(changedValue.Get() == 10);
        Require(!registry.Contains("registry.changed"));

        Require(registry.Apply("registry.applied"));
        Require(!registry.Contains("registry.applied"));

        const Paramount::SettingSnapshotEntry restoredEntry{
            "registry.restored",
            std::any{ 30 }
        };

        Require(registry.RestoreValue(restoredEntry));
        Require(restoredValue.Get() == 30);
        Require(!registry.Contains("registry.restored"));

        Paramount::RegistrySnapshot snapshot;
        snapshot.Entries.push_back(
            Paramount::SettingSnapshotEntry{
                "registry.snapshot",
                std::any{ 40 }
            }
        );

        const Paramount::SnapshotRestoreResult restoreResult = registry.RestoreSnapshot(snapshot);
        Require(restoreResult.Succeeded());
        Require(restoreResult.RestoredCount == 1);
        Require(snapshotValue.Get() == 40);
        Require(!registry.Contains("registry.snapshot"));
    }

    struct ReentrantCopyValue
    {
        explicit ReentrantCopyValue(int value)
            : Value{ value }
        {
        }

        ReentrantCopyValue(const ReentrantCopyValue& other)
            : Value{ other.Value }
        {
            if (OnCopy)
                OnCopy();
        }

        ReentrantCopyValue& operator=(const ReentrantCopyValue& other)
        {
            Value = other.Value;
            return *this;
        }

        static inline std::function<void()> OnCopy;
        int Value = 0;
    };

    void TestRegistryMarkSavedFinishesAfterReentrantUnregistration()
    {
        Paramount::Setting<ReentrantCopyValue> value{
            "registry.saved",
            ReentrantCopyValue{ 1 }
        };
        Paramount::Registry registry;
        auto registration = registry.Register(value);

        Require(value.Set(ReentrantCopyValue{ 2 }));

        ReentrantCopyValue::OnCopy = [&registration]
        {
            registration.Reset();
        };

        Require(registry.MarkSaved("registry.saved"));
        ReentrantCopyValue::OnCopy = nullptr;

        Require(!registry.Contains("registry.saved"));
        Require(value.Get().Value == 2);
    }

    void TestBulkApplicationOrder()
    {
        Paramount::Setting<int> alpha{ "settings.alpha", 1 };
        Paramount::Setting<int> beta{ "settings.beta", 2 };
        Paramount::Setting<int> gamma{ "settings.gamma", 3 };
        Paramount::Registry registry;

        auto gammaRegistration = registry.Register(gamma);
        auto alphaRegistration = registry.Register(alpha);
        auto betaRegistration = registry.Register(beta);

        std::vector<std::string> applied;
        alpha.AddOnApply([&](const int&) { applied.emplace_back("alpha"); });
        beta.AddOnApply([&](const int&) { applied.emplace_back("beta"); });
        gamma.AddOnApply([&](const int&) { applied.emplace_back("gamma"); });

        registry.ApplyAll();

        Require(applied.size() == 3);
        Require(applied[0] == "alpha");
        Require(applied[1] == "beta");
        Require(applied[2] == "gamma");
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
        bool replacementInstalled = false;

        second.AddOnApply([&](const int&) { ++secondApplyCount; });
        replacement.AddOnApply([&](const int&) { ++replacementApplyCount; });
        first.AddOnApply(
            [&](const int&)
            {
                if (replacementInstalled)
                    return;

                replacementInstalled = true;
                secondRegistration.Reset();
                replacementRegistration = registry.Register(replacement);
            }
        );

        registry.ApplyAll();
        Require(secondApplyCount == 0);
        Require(replacementApplyCount == 0);
        Require(registry.Contains("b.second"));

        registry.ApplyAll();
        Require(replacementApplyCount == 1);
    }

    void TestBulkApplicationStopsAfterException()
    {
        Paramount::Setting<int> first{ "a.first", 1 };
        Paramount::Setting<int> second{ "b.second", 2 };
        Paramount::Registry registry;

        auto firstRegistration = registry.Register(first);
        auto secondRegistration = registry.Register(second);

        int secondApplyCount = 0;
        first.AddOnApply(
            [](const int&)
            {
                throw std::runtime_error{ "Expected bulk application failure." };
            }
        );
        second.AddOnApply([&](const int&) { ++secondApplyCount; });

        RequireThrows([&] { registry.ApplyAll(); });
        Require(secondApplyCount == 0);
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

    void TestIdentifierAndCategoryValidation()
    {
        const std::vector<std::string> invalidPaths{
            "",
            ".leading",
            "trailing.",
            "double..segment",
            "graphics display.width",
            "graphics/width",
            "graphics..width",
            "graphics."
        };

        for (const auto& identifier : invalidPaths)
        {
            RequireThrows(
                [&]
                {
                    Paramount::Setting<int> invalid{ identifier, 0 };
                }
            );
        }

        RequireThrows(
            []
            {
                Paramount::Setting<int> invalid{ "valid.identifier", 0, "" };
            }
        );
        RequireThrows(
            []
            {
                Paramount::Setting<int> invalid{ "valid.identifier", 0, "invalid..category" };
            }
        );

        Paramount::Setting<int> rootSetting{ "language", 0 };
        Paramount::Setting<int> explicitSetting{ "window_mode", 0, "graphics.display" };
        Require(rootSetting.GetCategoryPath().empty());
        Require(explicitSetting.GetCategoryPath() == "graphics.display");
    }

    void TestValidation()
    {
        Paramount::Setting<int> setting{
            "graphics.render_scale",
            10
        };

        int changeCount = 0;
        setting.AddOnChanged(
            [&](const int&, const int&)
            {
                ++changeCount;
            }
        );

        Require(!setting.HasValidator());

        setting.SetValidator(
            [](const int& value) -> std::optional<std::string>
            {
                if (value < 1 || value > 20)
                    return "Render scale must be between 1 and 20.";

                return std::nullopt;
            }
        );

        Require(setting.HasValidator());
        Require(setting.Set(15));
        Require(setting.Get() == 15);
        Require(changeCount == 1);

        RequireThrows(
            [&]
            {
                setting.Set(25);
            }
        );
        Require(setting.Get() == 15);
        Require(changeCount == 1);

        Paramount::Registry registry;
        auto registration = registry.Register(setting);

        RequireThrows(
            [&]
            {
                registry.Set("graphics.render_scale", std::any{ 30 });
            }
        );
        Require(setting.Get() == 15);
        Require(changeCount == 1);

        Require(registry.Set("graphics.render_scale", std::any{ 18 }));
        Require(setting.Get() == 18);
        Require(changeCount == 2);

        Require(setting.Reset());
        Require(setting.Get() == 10);
        Require(changeCount == 3);

        setting.ClearValidator();
        Require(!setting.HasValidator());
        Require(setting.Set(100));
        Require(setting.Get() == 100);
        Require(changeCount == 4);
    }

    void TestValidatorInstallationAndExceptions()
    {
        Paramount::Setting<int> setting{
            "audio.volume",
            50
        };

        RequireThrows(
            [&]
            {
                setting.SetValidator(
                    [](const int& value) -> std::optional<std::string>
                    {
                        if (value < 0 || value > 40)
                            return "Volume is outside the supported range.";

                        return std::nullopt;
                    }
                );
            }
        );

        Require(!setting.HasValidator());
        Require(setting.Get() == 50);

        setting.SetValidator(
            [](const int& value) -> std::optional<std::string>
            {
                if (value < 0 || value > 100)
                    return "Volume is outside the supported range.";

                return std::nullopt;
            }
        );

        RequireThrows(
            [&]
            {
                setting.SetValidator(
                    [](const int& value) -> std::optional<std::string>
                    {
                        if (value < 0 || value > 40)
                            return "Replacement validator rejected the current value.";

                        return std::nullopt;
                    }
                );
            }
        );

        Require(setting.HasValidator());
        Require(setting.Set(60));
        Require(setting.Get() == 60);

        RequireThrows(
            [&]
            {
                setting.SetValidator(
                    [](const int&) -> std::optional<std::string>
                    {
                        throw std::runtime_error{ "Validator failure." };
                    }
                );
            }
        );

        Require(setting.HasValidator());
        Require(setting.Set(70));
        Require(setting.Get() == 70);

        setting.SetValidator(
            [](const int& value) -> std::optional<std::string>
            {
                if (value == 80)
                    throw std::runtime_error{ "Validator failure." };

                return std::nullopt;
            }
        );

        RequireThrows(
            [&]
            {
                setting.Set(80);
            }
        );
        Require(setting.Get() == 70);

        RequireThrows(
            [&]
            {
                setting.SetValidator({});
            }
        );
        Require(setting.HasValidator());
    }

    void TestValidatorCanClearItselfDuringValidation()
    {
        Paramount::Setting<int> setting{
            "audio.volume",
            50
        };

        setting.SetValidator(
            [&setting](const int& value) -> std::optional<std::string>
            {
                if (value == 60)
                    setting.ClearValidator();

                if (value < 0 || value > 100)
                    return "Volume is outside the supported range.";

                return std::nullopt;
            }
        );

        Require(setting.HasValidator());
        Require(setting.Set(60));
        Require(setting.Get() == 60);
        Require(!setting.HasValidator());

        Require(setting.Set(120));
        Require(setting.Get() == 120);
    }

    void TestValidatorRejectsDefaultValue()
    {
        Paramount::Setting<int> setting{
            "interface.scale",
            100
        };

        RequireThrows(
            [&]
            {
                setting.SetValidator(
                    [](const int& value) -> std::optional<std::string>
                    {
                        if (value > 50)
                            return "Scale is too small.";

                        return std::nullopt;
                    }
                );
            }
        );

        Require(!setting.HasValidator());
        Require(setting.Get() == 100);
    }

    struct CopyTrackedChangeCallback
    {
        explicit CopyTrackedChangeCallback(int& copyCount)
            : CopyCount{ &copyCount }
        {
        }

        CopyTrackedChangeCallback(const CopyTrackedChangeCallback& other)
            : CopyCount{ other.CopyCount }
        {
            ++(*CopyCount);
        }

        CopyTrackedChangeCallback(CopyTrackedChangeCallback&&) noexcept = default;

        void operator()(const int&, const int&) const
        {
        }

        int* CopyCount = nullptr;
    };

    struct CopyTrackedApplyCallback
    {
        explicit CopyTrackedApplyCallback(int& copyCount)
            : CopyCount{ &copyCount }
        {
        }

        CopyTrackedApplyCallback(const CopyTrackedApplyCallback& other)
            : CopyCount{ other.CopyCount }
        {
            ++(*CopyCount);
        }

        CopyTrackedApplyCallback(CopyTrackedApplyCallback&&) noexcept = default;

        void operator()(const int&) const
        {
        }

        int* CopyCount = nullptr;
    };

    struct CopyTrackedValidator
    {
        explicit CopyTrackedValidator(int& copyCount)
            : CopyCount{ &copyCount }
        {
        }

        CopyTrackedValidator(const CopyTrackedValidator& other)
            : CopyCount{ other.CopyCount }
        {
            ++(*CopyCount);
        }

        CopyTrackedValidator(CopyTrackedValidator&&) noexcept = default;

        std::optional<std::string> operator()(const int&) const
        {
            return std::nullopt;
        }

        int* CopyCount = nullptr;
    };

    void TestSettingDoesNotCopyCallablesDuringDispatch()
    {
        Paramount::Setting<int> value{ "callbacks.copy_tracking", 0 };

        int changeCopies = 0;
        CopyTrackedChangeCallback changeCallable{ changeCopies };
        Paramount::Setting<int>::ChangeCallback changeCallback{ changeCallable };
        const int changeCopiesAfterSetup = changeCopies;
        value.AddOnChanged(std::move(changeCallback));

        int applyCopies = 0;
        CopyTrackedApplyCallback applyCallable{ applyCopies };
        Paramount::Setting<int>::ApplyCallback applyCallback{ applyCallable };
        const int applyCopiesAfterSetup = applyCopies;
        value.AddOnApply(std::move(applyCallback));

        int validatorCopies = 0;
        CopyTrackedValidator validatorCallable{ validatorCopies };
        Paramount::Setting<int>::Validator validator{ validatorCallable };
        value.SetValidator(std::move(validator));
        const int validatorCopiesAfterSetup = validatorCopies;

        Require(value.Set(1));
        Require(changeCopies == changeCopiesAfterSetup);
        Require(validatorCopies == validatorCopiesAfterSetup);

        value.Apply();
        Require(applyCopies == applyCopiesAfterSetup);

        Require(value.Set(2));
        Require(changeCopies == changeCopiesAfterSetup);
        Require(validatorCopies == validatorCopiesAfterSetup);
    }

    struct ReentrantComparableValue
    {
        explicit ReentrantComparableValue(int value)
            : Value{ value }
        {
        }

        ReentrantComparableValue(const ReentrantComparableValue&) = default;
        ReentrantComparableValue& operator=(const ReentrantComparableValue&) = default;

        bool operator==(const ReentrantComparableValue& other) const
        {
            if (OnCompare)
                OnCompare();

            return Value == other.Value;
        }

        static inline std::function<void()> OnCompare;
        int Value = 0;
    };

    struct CopyOnlyValue
    {
        explicit CopyOnlyValue(int value)
            : Value{ value }
        {
        }

        CopyOnlyValue(const CopyOnlyValue&) = default;
        CopyOnlyValue& operator=(const CopyOnlyValue&) = default;

        CopyOnlyValue(CopyOnlyValue&&) = delete;
        CopyOnlyValue& operator=(CopyOnlyValue&&) = delete;

        int Value = 0;
    };

    static_assert(std::is_copy_constructible_v<CopyOnlyValue>);
    static_assert(std::is_copy_assignable_v<CopyOnlyValue>);
    static_assert(!std::is_move_constructible_v<CopyOnlyValue>);
    static_assert(!std::is_move_assignable_v<CopyOnlyValue>);

    void TestCopyOnlyTemporaryValues()
    {
        Paramount::Setting<CopyOnlyValue> value{
            "custom.copy_only_temporary",
            CopyOnlyValue{ 10 }
        };

        Require(value.Get().Value == 10);
        Require(value.Set(CopyOnlyValue{ 20 }));
        Require(value.Get().Value == 20);

        Paramount::Setting<CopyOnlyValue> categorizedValue{
            "custom.copy_only_categorized_temporary",
            CopyOnlyValue{ 30 },
            "custom.copy_only"
        };

        Require(categorizedValue.Get().Value == 30);
        Require(categorizedValue.GetCategoryPath() == "custom.copy_only");
    }

    struct ThrowingCopyValue
    {
        explicit ThrowingCopyValue(int value)
            : Value{ value }
        {
        }

        ThrowingCopyValue(const ThrowingCopyValue& other)
            : Value{ other.Value }
        {
            if (CopiesBeforeThrow == 0)
                throw std::runtime_error{ "Expected copy construction failure." };

            if (CopiesBeforeThrow > 0)
                --CopiesBeforeThrow;
        }

        ThrowingCopyValue& operator=(const ThrowingCopyValue& other)
        {
            Value = other.Value;
            return *this;
        }

        ThrowingCopyValue(ThrowingCopyValue&&) noexcept = default;
        ThrowingCopyValue& operator=(ThrowingCopyValue&&) = delete;

        static inline int CopiesBeforeThrow = -1;
        int Value = 0;
    };

    void TestSettingPreparesNotificationsBeforeMutation()
    {
        ThrowingCopyValue defaultValue{ 10 };
        Paramount::Setting<ThrowingCopyValue> setting{
            "custom.throwing_copy",
            defaultValue
        };

        int callbackCount = 0;
        setting.AddOnChanged(
            [&](const ThrowingCopyValue&, const ThrowingCopyValue&)
            {
                ++callbackCount;
            }
        );

        ThrowingCopyValue candidate{ 20 };
        ThrowingCopyValue::CopiesBeforeThrow = 2;

        RequireThrows([&] { setting.Set(candidate); });

        ThrowingCopyValue::CopiesBeforeThrow = -1;

        Require(setting.Get().Value == 10);
        Require(callbackCount == 0);
    }

    struct ThrowingComparableValue
    {
        explicit ThrowingComparableValue(int value)
            : Value{ value }
        {
        }

        ThrowingComparableValue(const ThrowingComparableValue& other)
            : Value{ other.Value }
        {
            if (ThrowOnCopyConstruction)
                throw std::runtime_error{ "Expected saved-value copy failure." };
        }

        ThrowingComparableValue& operator=(const ThrowingComparableValue& other)
        {
            Value = other.Value;

            if (ThrowOnCopyAssignment)
                throw std::runtime_error{ "Expected saved-value assignment failure." };

            return *this;
        }

        ThrowingComparableValue(ThrowingComparableValue&&) noexcept = default;
        ThrowingComparableValue& operator=(ThrowingComparableValue&&) = delete;

        friend bool operator==(
            const ThrowingComparableValue& left,
            const ThrowingComparableValue& right
        )
        {
            return left.Value == right.Value;
        }

        static inline bool ThrowOnCopyConstruction = false;
        static inline bool ThrowOnCopyAssignment = false;
        int Value = 0;
    };

    void TestMarkSavedPreservesBaselineWhenCopyFails()
    {
        ThrowingComparableValue defaultValue{ 10 };
        Paramount::Setting<ThrowingComparableValue> setting{
            "custom.throwing_saved",
            defaultValue
        };

        ThrowingComparableValue candidate{ 20 };
        Require(setting.Set(candidate));
        Require(setting.IsDirty());

        ThrowingComparableValue::ThrowOnCopyConstruction = true;
        ThrowingComparableValue::ThrowOnCopyAssignment = true;

        RequireThrows([&] { setting.MarkSaved(); });

        ThrowingComparableValue::ThrowOnCopyConstruction = false;
        ThrowingComparableValue::ThrowOnCopyAssignment = false;

        Require(setting.IsDirty());

        setting.MarkSaved();
        Require(!setting.IsDirty());
    }

    struct NonComparableValue
    {
        int Value = 0;
    };

    void TestCopyOnlyValueSupport()
    {
        CopyOnlyValue defaultValue{ 10 };
        Paramount::Setting<CopyOnlyValue> setting{
            "custom.copy_only",
            defaultValue
        };

        Paramount::Registry registry;
        auto registration = registry.Register(setting);

        Require(setting.Get().Value == 10);

        CopyOnlyValue updatedValue{ 20 };
        Require(setting.Set(updatedValue));
        Require(setting.Get().Value == 20);

        Require(setting.Reset());
        Require(setting.Get().Value == 10);

        Require(registry.Set("custom.copy_only", std::any{ updatedValue }));
        Require(setting.Get().Value == 20);

        const auto retrievedValue = registry.Get<CopyOnlyValue>("custom.copy_only");
        Require(retrievedValue.has_value());
        Require(retrievedValue->Value == 20);
    }


    void TestRegistrySnapshot()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Setting<std::string> language{ "language", "en" };

        Paramount::Registry sourceRegistry;
        auto widthRegistration = sourceRegistry.Register(width);
        auto vsyncRegistration = sourceRegistry.Register(vsync);
        auto languageRegistration = sourceRegistry.Register(language);

        width.Set(1920);
        vsync.Set(false);
        language.Set("es");

        const Paramount::RegistrySnapshot snapshot = sourceRegistry.GetSnapshot();

        Require(snapshot.Entries.size() == 3);
        Require(snapshot.Entries[0].Identifier == "graphics.vsync");
        Require(snapshot.Entries[1].Identifier == "graphics.width");
        Require(snapshot.Entries[2].Identifier == "language");
        Require(std::any_cast<bool>(snapshot.Entries[0].Value) == false);
        Require(std::any_cast<int>(snapshot.Entries[1].Value) == 1920);
        Require(std::any_cast<std::string>(snapshot.Entries[2].Value) == "es");

        Paramount::Setting<int> targetWidth{ "graphics.width", 800 };
        Paramount::Setting<bool> targetVSync{ "graphics.vsync", true };
        Paramount::Setting<std::string> targetLanguage{ "language", "en" };

        Paramount::Registry targetRegistry;
        auto targetWidthRegistration = targetRegistry.Register(targetWidth);
        auto targetVSyncRegistration = targetRegistry.Register(targetVSync);
        auto targetLanguageRegistration = targetRegistry.Register(targetLanguage);

        width.Set(2560);
        vsync.Set(true);
        language.Set("fr");

        for (const auto& entry : snapshot.Entries)
            Require(targetRegistry.RestoreValue(entry));

        Require(targetWidth.Get() == 1920);
        Require(!targetVSync.Get());
        Require(targetLanguage.Get() == "es");
        Require(width.Get() == 2560);
        Require(vsync.Get());
        Require(language.Get() == "fr");
    }

    void TestSnapshotRestorationFailures()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<std::string> title{ "window.title", "Paramount" };
        Paramount::Registry registry;

        auto widthRegistration = registry.Register(width);
        auto titleRegistration = registry.Register(title);

        const Paramount::SettingSnapshotEntry missingEntry{
            "graphics.missing",
            std::any{ 10 }
        };
        const Paramount::SettingSnapshotEntry mismatchedEntry{
            "graphics.width",
            std::any{ std::string{ "wide" } }
        };

        Require(!registry.RestoreValue(missingEntry));
        Require(!registry.RestoreValue(mismatchedEntry));
        Require(width.Get() == 1280);
        Require(title.Get() == "Paramount");
    }

    void TestSnapshotRestorationUsesValidationAndCallbacks()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        int changeCount = 0;
        width.AddOnChanged(
            [&](const int&, const int&)
            {
                ++changeCount;
            }
        );
        width.SetValidator(
            [](const int& value) -> std::optional<std::string>
            {
                if (value < 640 || value > 7680)
                    return "Width is outside the supported range.";

                return std::nullopt;
            }
        );

        Require(registry.RestoreValue(
            Paramount::SettingSnapshotEntry{ "graphics.width", std::any{ 1920 } }
        ));
        Require(width.Get() == 1920);
        Require(changeCount == 1);

        RequireThrows(
            [&]
            {
                registry.RestoreValue(
                    Paramount::SettingSnapshotEntry{ "graphics.width", std::any{ 320 } }
                );
            }
        );
        Require(width.Get() == 1920);
        Require(changeCount == 1);

        Require(registry.RestoreValue(
            Paramount::SettingSnapshotEntry{ "graphics.width", std::any{ 1920 } }
        ));
        Require(changeCount == 1);
    }

    void TestSnapshotSupportsCopyOnlyValues()
    {
        CopyOnlyValue defaultValue{ 10 };
        Paramount::Setting<CopyOnlyValue> setting{
            "custom.copy_only",
            defaultValue
        };
        Paramount::Registry registry;
        auto registration = registry.Register(setting);

        CopyOnlyValue updatedValue{ 25 };
        Require(setting.Set(updatedValue));

        const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();
        Require(snapshot.Entries.size() == 1);
        Require(std::any_cast<CopyOnlyValue>(snapshot.Entries[0].Value).Value == 25);

        Require(setting.Set(defaultValue));
        Require(registry.RestoreValue(snapshot.Entries[0]));
        Require(setting.Get().Value == 25);
    }



    void TestRegistrySnapshotRestoration()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto vsyncRegistration = registry.Register(vsync);

        const Paramount::RegistrySnapshot snapshot{
            {
                { "graphics.vsync", std::any{ false } },
                { "graphics.width", std::any{ 1920 } }
            }
        };

        const auto result = registry.RestoreSnapshot(snapshot);

        Require(result.Succeeded());
        Require(result.Status == Paramount::SnapshotRestoreStatus::Success);
        Require(result.RestoredCount == 2);
        Require(result.FailedIdentifier.empty());
        Require(width.Get() == 1920);
        Require(!vsync.Get());
    }

    void TestRegistrySnapshotRestorationPreflight()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto vsyncRegistration = registry.Register(vsync);

        const Paramount::RegistrySnapshot missingSnapshot{
            {
                { "graphics.width", std::any{ 1920 } },
                { "graphics.missing", std::any{ 10 } }
            }
        };
        const auto missingResult = registry.RestoreSnapshot(missingSnapshot);

        Require(!missingResult.Succeeded());
        Require(missingResult.Status == Paramount::SnapshotRestoreStatus::MissingSetting);
        Require(missingResult.RestoredCount == 0);
        Require(missingResult.FailedIdentifier == "graphics.missing");
        Require(width.Get() == 1280);

        const Paramount::RegistrySnapshot mismatchedSnapshot{
            {
                { "graphics.width", std::any{ 1920 } },
                { "graphics.vsync", std::any{ std::string{ "enabled" } } }
            }
        };
        const auto mismatchedResult = registry.RestoreSnapshot(mismatchedSnapshot);

        Require(!mismatchedResult.Succeeded());
        Require(mismatchedResult.Status == Paramount::SnapshotRestoreStatus::TypeMismatch);
        Require(mismatchedResult.RestoredCount == 0);
        Require(mismatchedResult.FailedIdentifier == "graphics.vsync");
        Require(width.Get() == 1280);
        Require(vsync.Get());
    }

    void TestRegistrySnapshotRestorationRejectsDuplicateIdentifiers()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        const Paramount::RegistrySnapshot snapshot{
            {
                { "graphics.width", std::any{ 1920 } },
                { "graphics.width", std::any{ 2560 } }
            }
        };

        const auto result = registry.RestoreSnapshot(snapshot);

        Require(!result.Succeeded());
        Require(result.Status == Paramount::SnapshotRestoreStatus::DuplicateIdentifier);
        Require(result.RestoredCount == 0);
        Require(result.FailedIdentifier == "graphics.width");
        Require(width.Get() == 1280);
    }

    void TestRegistrySnapshotRestorationUsesNormalMutationPath()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Registry registry;
        auto registration = registry.Register(width);

        int changeCount = 0;
        width.AddOnChanged(
            [&](const int&, const int&)
            {
                ++changeCount;
            }
        );
        width.SetValidator(
            [](const int& value) -> std::optional<std::string>
            {
                if (value < 640 || value > 7680)
                    return "Width is outside the supported range.";

                return std::nullopt;
            }
        );

        const Paramount::RegistrySnapshot validSnapshot{
            {
                { "graphics.width", std::any{ 1920 } }
            }
        };
        const auto validResult = registry.RestoreSnapshot(validSnapshot);

        Require(validResult.Succeeded());
        Require(width.Get() == 1920);
        Require(changeCount == 1);

        const Paramount::RegistrySnapshot invalidSnapshot{
            {
                { "graphics.width", std::any{ 320 } }
            }
        };

        RequireThrows([&] { registry.RestoreSnapshot(invalidSnapshot); });
        Require(width.Get() == 1920);
        Require(changeCount == 1);
    }

    void TestRegistrySnapshotRestorationDetectsRegistrationChanges()
    {
        Paramount::Setting<int> first{ "graphics.first", 10 };
        Paramount::Setting<int> second{ "graphics.second", 20 };
        Paramount::Setting<int> replacement{ "graphics.second", 30 };
        Paramount::Registry registry;

        auto firstRegistration = registry.Register(first);
        auto secondRegistration = registry.Register(second);
        Paramount::Registration replacementRegistration;

        first.AddOnChanged(
            [&](const int&, const int&)
            {
                secondRegistration.Reset();
                replacementRegistration = registry.Register(replacement);
            }
        );

        const Paramount::RegistrySnapshot snapshot{
            {
                { "graphics.first", std::any{ 100 } },
                { "graphics.second", std::any{ 200 } }
            }
        };

        const auto result = registry.RestoreSnapshot(snapshot);

        Require(!result.Succeeded());
        Require(result.Status == Paramount::SnapshotRestoreStatus::RegistrationChanged);
        Require(result.RestoredCount == 1);
        Require(result.FailedIdentifier == "graphics.second");
        Require(first.Get() == 100);
        Require(second.Get() == 20);
        Require(replacement.Get() == 30);
    }

    void TestRegistrySnapshotRestorationCallbackException()
    {
        Paramount::Setting<int> first{ "graphics.first", 10 };
        Paramount::Setting<int> second{ "graphics.second", 20 };
        Paramount::Registry registry;
        auto firstRegistration = registry.Register(first);
        auto secondRegistration = registry.Register(second);

        second.AddOnChanged(
            [](const int&, const int&)
            {
                throw std::runtime_error{ "Change callback failed." };
            }
        );

        const Paramount::RegistrySnapshot snapshot{
            {
                { "graphics.first", std::any{ 100 } },
                { "graphics.second", std::any{ 200 } }
            }
        };

        RequireThrows([&] { registry.RestoreSnapshot(snapshot); });
        Require(first.Get() == 100);
        Require(second.Get() == 200);
    }

    void TestDirtyStateTracking()
    {
        Paramount::Setting<int> value{ "graphics.width", 1280 };

        Require(!value.IsModified());
        Require(!value.IsDirty());

        Require(value.Set(1920));
        Require(value.IsModified());
        Require(value.IsDirty());

        value.MarkSaved();
        Require(value.IsModified());
        Require(!value.IsDirty());

        Require(value.Set(2560));
        Require(value.IsModified());
        Require(value.IsDirty());

        Require(value.Set(1920));
        Require(value.IsModified());
        Require(!value.IsDirty());

        Require(value.Reset());
        Require(!value.IsModified());
        Require(value.IsDirty());

        value.MarkSaved();
        Require(!value.IsModified());
        Require(!value.IsDirty());
    }

    void TestDirtyStateIsIndependentFromDefaultValue()
    {
        Paramount::Setting<int> value{ "audio.volume", 50 };

        Require(value.Set(75));
        value.MarkSaved();

        Require(value.GetDefault() == 50);
        Require(value.Get() == 75);
        Require(value.IsModified());
        Require(!value.IsDirty());

        Require(value.Reset());
        Require(!value.IsModified());
        Require(value.IsDirty());
    }

    void TestDirtyStateWithCallbacksAndValidation()
    {
        Paramount::Setting<int> value{ "window.width", 1280 };
        int changeCount = 0;

        value.AddOnChanged(
            [&](const int&, const int&)
            {
                ++changeCount;
            }
        );

        value.SetValidator(
            [](const int& candidate) -> std::optional<std::string>
            {
                if (candidate < 640 || candidate > 7680)
                    return "Window width is outside the supported range.";

                return std::nullopt;
            }
        );

        Require(value.Set(1920));
        Require(value.IsDirty());
        Require(changeCount == 1);

        RequireThrows([&] { value.Set(320); });
        Require(value.Get() == 1920);
        Require(value.IsDirty());
        Require(changeCount == 1);

        value.MarkSaved();
        Require(!value.IsDirty());
        Require(changeCount == 1);
    }

    void TestMarkSavedSupportsCopyOnlyValues()
    {
        CopyOnlyValue defaultValue{ 10 };
        Paramount::Setting<CopyOnlyValue> value{
            "custom.copy_only_saved",
            defaultValue
        };

        CopyOnlyValue updatedValue{ 20 };
        Require(value.Set(updatedValue));
        value.MarkSaved();
        Require(value.Get().Value == 20);
    }


    void TestRegistryDirtyStateEnumeration()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Setting<NonComparableValue> custom{
            "custom.value",
            NonComparableValue{ 1 }
        };

        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto vsyncRegistration = registry.Register(vsync);
        auto customRegistration = registry.Register(custom);

        auto states = registry.GetDirtyStates();
        Require(states.size() == 3);
        Require(states[0].Identifier == "custom.value");
        Require(!states[0].IsDirty.has_value());
        Require(states[1].Identifier == "graphics.vsync");
        Require(states[1].IsDirty == false);
        Require(states[2].Identifier == "graphics.width");
        Require(states[2].IsDirty == false);

        Require(width.Set(1920));
        Require(vsync.Set(false));

        states = registry.GetDirtyStates();
        Require(states[0].Identifier == "custom.value");
        Require(!states[0].IsDirty.has_value());
        Require(states[1].IsDirty == true);
        Require(states[2].IsDirty == true);
    }

    void TestRegistrySnapshotHandlesReentrantUnregistration()
    {
        Paramount::Setting<ReentrantCopyValue> value{
            "reentrant.value",
            ReentrantCopyValue{ 1 }
        };
        Paramount::Registry registry;
        auto registration = registry.Register(value);

        ReentrantCopyValue::OnCopy = [&registration]
        {
            registration.Reset();
        };

        const Paramount::RegistrySnapshot snapshot = registry.GetSnapshot();
        ReentrantCopyValue::OnCopy = nullptr;

        Require(snapshot.Entries.empty());
        Require(!registry.Contains("reentrant.value"));
    }

    void TestRegistryTypedReadHandlesReentrantReplacement()
    {
        Paramount::Setting<ReentrantCopyValue> value{
            "reentrant.value",
            ReentrantCopyValue{ 1 }
        };
        Paramount::Setting<ReentrantCopyValue> replacement{
            "reentrant.value",
            ReentrantCopyValue{ 2 }
        };
        Paramount::Registry registry;
        auto registration = registry.Register(value);
        Paramount::Registration replacementRegistration;
        bool replaced = false;

        ReentrantCopyValue::OnCopy = [&]
        {
            if (replaced)
                return;

            replaced = true;
            registration.Reset();
            replacementRegistration = registry.Register(replacement);
        };

        const auto result = registry.Get<ReentrantCopyValue>("reentrant.value");
        ReentrantCopyValue::OnCopy = nullptr;

        Require(!result.has_value());
        Require(registry.Contains("reentrant.value"));

        const auto replacementValue = registry.Get<ReentrantCopyValue>("reentrant.value");
        Require(replacementValue.has_value());
        Require(replacementValue->Value == 2);
    }

    void TestRegistryDirtyStateHandlesReentrantUnregistration()
    {
        Paramount::Setting<ReentrantComparableValue> value{
            "reentrant.value",
            ReentrantComparableValue{ 1 }
        };
        Paramount::Registry registry;
        auto registration = registry.Register(value);

        ReentrantComparableValue::OnCompare = [&registration]
        {
            registration.Reset();
        };

        const auto states = registry.GetDirtyStates();
        ReentrantComparableValue::OnCompare = nullptr;

        Require(states.empty());
        Require(!registry.Contains("reentrant.value"));
    }

    void TestRegistryMarkSaved()
    {
        Paramount::Setting<int> width{ "graphics.width", 1280 };
        Paramount::Setting<bool> vsync{ "graphics.vsync", true };
        Paramount::Registry registry;
        auto widthRegistration = registry.Register(width);
        auto vsyncRegistration = registry.Register(vsync);

        int callbackCount = 0;
        width.AddOnChanged(
            [&](const int&, const int&)
            {
                ++callbackCount;
            }
        );

        Require(width.Set(1920));
        Require(vsync.Set(false));
        Require(width.IsDirty());
        Require(vsync.IsDirty());

        Require(registry.MarkSaved("graphics.width"));
        Require(!width.IsDirty());
        Require(vsync.IsDirty());
        Require(callbackCount == 1);

        Require(!registry.MarkSaved("graphics.missing"));
        Require(callbackCount == 1);
    }

    void TestNonComparableValueAssignments()
    {
        Paramount::Setting<NonComparableValue> value{
            "custom.non_comparable",
            NonComparableValue{ 4 }
        };
        int callbackCount = 0;

        value.AddOnChanged(
            [&](const NonComparableValue&, const NonComparableValue&)
            {
                ++callbackCount;
            }
        );

        Require(value.Set(NonComparableValue{ 4 }));
        Require(value.Get().Value == 4);
        Require(callbackCount == 1);
        Require(value.Set(NonComparableValue{ 4 }));
        Require(callbackCount == 2);
    }
}

int main()
{
    TestTypedAndDynamicAccess();
    TestChangeCallbacks();
    TestChangeCallbackReentrancy();
    TestChangeCallbackSnapshot();
    TestCallbackExceptions();
    TestApplyCallbacks();
    TestApplyCallbackSnapshot();
    TestEmptyCallbacksAreRejected();
    TestRegistrationLifetime();
    TestRegistrationMoveSemantics();
    TestMonotonicIdentifierExhaustion();
    TestDuplicateRegistration();
    TestCategoryEnumeration();
    TestCategoryMetadataIsRegistryScoped();
    TestExplicitApplication();
    TestRegistryOperationsFinishAfterReentrantUnregistration();
    TestRegistryMarkSavedFinishesAfterReentrantUnregistration();
    TestBulkApplicationOrder();
    TestBulkApplicationAfterUnregistration();
    TestBulkApplicationStopsAfterException();
    TestAutomaticCategoryLifetime();
    TestIdentifierAndCategoryValidation();
    TestValidation();
    TestValidatorInstallationAndExceptions();
    TestValidatorCanClearItselfDuringValidation();
    TestSettingDoesNotCopyCallablesDuringDispatch();
    TestValidatorRejectsDefaultValue();
    TestSettingPreparesNotificationsBeforeMutation();
    TestMarkSavedPreservesBaselineWhenCopyFails();
    TestCopyOnlyValueSupport();
    TestCopyOnlyTemporaryValues();
    TestRegistrySnapshot();
    TestSnapshotRestorationFailures();
    TestSnapshotRestorationUsesValidationAndCallbacks();
    TestSnapshotSupportsCopyOnlyValues();
    TestRegistrySnapshotRestoration();
    TestRegistrySnapshotRestorationPreflight();
    TestRegistrySnapshotRestorationRejectsDuplicateIdentifiers();
    TestRegistrySnapshotRestorationUsesNormalMutationPath();
    TestRegistrySnapshotRestorationDetectsRegistrationChanges();
    TestRegistrySnapshotRestorationCallbackException();
    TestDirtyStateTracking();
    TestDirtyStateIsIndependentFromDefaultValue();
    TestDirtyStateWithCallbacksAndValidation();
    TestMarkSavedSupportsCopyOnlyValues();
    TestRegistryDirtyStateEnumeration();
    TestRegistrySnapshotHandlesReentrantUnregistration();
    TestRegistryTypedReadHandlesReentrantReplacement();
    TestRegistryDirtyStateHandlesReentrantUnregistration();
    TestRegistryMarkSaved();
    TestNonComparableValueAssignments();
    return 0;
}
