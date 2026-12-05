#pragma once

#include <algorithm>
#include <any>
#include <concepts>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <vector>

namespace Paramount
{
    namespace Detail
    {
        inline bool IsValidPath(std::string_view path)
        {
            if (path.empty())
                return false;

            bool hasCharacterInSegment = false;

            for (const unsigned char character : path)
            {
                if (character == '.')
                {
                    if (!hasCharacterInSegment)
                        return false;

                    hasCharacterInSegment = false;
                    continue;
                }

                const bool isLetter = (character >= 'a' && character <= 'z')
                    || (character >= 'A' && character <= 'Z');
                const bool isDigit = character >= '0' && character <= '9';

                if (!isLetter && !isDigit && character != '_' && character != '-')
                    return false;

                hasCharacterInSegment = true;
            }

            return hasCharacterInSegment;
        }

        inline std::string GetAutomaticCategory(std::string_view identifier)
        {
            const std::size_t separator = identifier.rfind('.');
            return separator == std::string_view::npos
                ? std::string{}
                : std::string{ identifier.substr(0, separator) };
        }

        template <typename T>
        concept EqualityComparable = requires(const T& left, const T& right)
        {
            { left == right } -> std::convertible_to<bool>;
        };
    }

    class SettingBase
    {
    public:
        explicit SettingBase(
            std::string identifier,
            std::optional<std::string> category = std::nullopt
        )
            : m_Identifier{ std::move(identifier) },
              m_ExplicitCategory{ std::move(category) },
              m_AutomaticCategory{ Detail::GetAutomaticCategory(m_Identifier) }
        {
            if (!Detail::IsValidPath(m_Identifier))
                throw std::invalid_argument{ "The setting identifier is invalid." };

            if (m_ExplicitCategory && !Detail::IsValidPath(*m_ExplicitCategory))
                throw std::invalid_argument{ "The explicit category path is invalid." };
        }

        virtual ~SettingBase() = default;

        SettingBase(const SettingBase&) = delete;
        SettingBase& operator=(const SettingBase&) = delete;
        SettingBase(SettingBase&&) = delete;
        SettingBase& operator=(SettingBase&&) = delete;

        const std::string& GetIdentifier() const noexcept
        {
            return m_Identifier;
        }

        const std::string& GetCategoryPath() const noexcept
        {
            return m_ExplicitCategory ? *m_ExplicitCategory : m_AutomaticCategory;
        }

        virtual std::type_index GetType() const noexcept = 0;
        virtual std::any GetValue() const = 0;
        virtual bool SetValue(const std::any& value) = 0;
        virtual void Apply() = 0;

    private:
        std::string m_Identifier;
        std::optional<std::string> m_ExplicitCategory;
        std::string m_AutomaticCategory;
    };

    template <typename T>
    class Setting final : public SettingBase
    {
        static_assert(std::is_copy_constructible_v<T>, "Setting values must be copy constructible.");
        static_assert(std::is_copy_assignable_v<T>, "Setting values must be copy assignable.");

    public:
        using ValueType = T;
        using ChangeCallback = std::function<void(const T&, const T&)>;
        using ApplyCallback = std::function<void(const T&)>;

        Setting(std::string identifier, T defaultValue)
            : SettingBase{ std::move(identifier) },
              m_DefaultValue{ std::move(defaultValue) },
              m_Value{ m_DefaultValue }
        {
        }

        Setting(std::string identifier, T defaultValue, std::string categoryPath)
            : SettingBase{ std::move(identifier), std::move(categoryPath) },
              m_DefaultValue{ std::move(defaultValue) },
              m_Value{ m_DefaultValue }
        {
        }

        const T& Get() const noexcept
        {
            return m_Value;
        }

        const T& GetDefault() const noexcept
        {
            return m_DefaultValue;
        }

        bool Set(T value)
        {
            if constexpr (Detail::EqualityComparable<T>)
            {
                if (m_Value == value)
                    return false;
            }

            T previousValue = m_Value;
            m_Value = std::move(value);
            const T currentValue = m_Value;
            const auto callbacks = m_Callbacks;

            for (const auto& callback : callbacks)
                callback(previousValue, currentValue);

            return true;
        }

        bool Reset()
        {
            return Set(m_DefaultValue);
        }

        std::uint64_t AddOnChanged(ChangeCallback callback)
        {
            if (!callback)
                throw std::invalid_argument{ "A change callback cannot be empty." };

            const std::uint64_t callbackId = m_NextCallbackId++;
            m_Callbacks.emplace_back(callbackId, std::move(callback));
            return callbackId;
        }

        bool RemoveOnChanged(std::uint64_t callbackId)
        {
            const auto iterator = std::find_if(
                m_Callbacks.begin(),
                m_Callbacks.end(),
                [callbackId](const auto& entry)
                {
                    return entry.first == callbackId;
                }
            );

            if (iterator == m_Callbacks.end())
                return false;

            m_Callbacks.erase(iterator);
            return true;
        }

        std::uint64_t AddOnApply(ApplyCallback callback)
        {
            if (!callback)
                throw std::invalid_argument{ "An apply callback cannot be empty." };

            const std::uint64_t callbackId = m_NextCallbackId++;
            m_ApplyCallbacks.emplace_back(callbackId, std::move(callback));
            return callbackId;
        }

        bool RemoveOnApply(std::uint64_t callbackId)
        {
            const auto iterator = std::find_if(
                m_ApplyCallbacks.begin(),
                m_ApplyCallbacks.end(),
                [callbackId](const auto& entry)
                {
                    return entry.first == callbackId;
                }
            );

            if (iterator == m_ApplyCallbacks.end())
                return false;

            m_ApplyCallbacks.erase(iterator);
            return true;
        }

        void Apply() override
        {
            const T currentValue = m_Value;
            const auto callbacks = m_ApplyCallbacks;

            for (const auto& callback : callbacks)
                callback(currentValue);
        }

        std::type_index GetType() const noexcept override
        {
            return typeid(T);
        }

        std::any GetValue() const override
        {
            return m_Value;
        }

        bool SetValue(const std::any& value) override
        {
            const T* typedValue = std::any_cast<T>(&value);
            if (!typedValue)
                return false;

            Set(*typedValue);
            return true;
        }

    private:
        T m_DefaultValue;
        T m_Value;
        std::uint64_t m_NextCallbackId = 1;
        std::vector<std::pair<std::uint64_t, ChangeCallback>> m_Callbacks;
        std::vector<std::pair<std::uint64_t, ApplyCallback>> m_ApplyCallbacks;
    };

    struct CategoryMetadata
    {
        std::string DisplayName;
        std::string Description;
        std::optional<int> Order;
    };

    struct CategoryNode
    {
        std::string Path;
        CategoryMetadata Metadata;
        bool HasMetadata = false;
        std::vector<std::string> SettingIdentifiers;
        std::vector<CategoryNode> Children;
    };

    namespace Detail
    {
        struct RegistryState
        {
            struct Entry
            {
                SettingBase* Setting = nullptr;
                std::string CategoryPath;
                std::uint64_t RegistrationId = 0;
            };

            std::map<std::string, Entry, std::less<>> Settings;
            std::map<std::string, CategoryMetadata, std::less<>> ExplicitCategories;
            std::uint64_t NextRegistrationId = 1;

            void Unregister(std::uint64_t registrationId) noexcept
            {
                for (auto iterator = Settings.begin(); iterator != Settings.end(); ++iterator)
                {
                    if (iterator->second.RegistrationId != registrationId)
                        continue;

                    Settings.erase(iterator);
                    return;
                }
            }
        };
    }

    class Registration
    {
    public:
        Registration() = default;

        ~Registration()
        {
            Reset();
        }

        Registration(const Registration&) = delete;
        Registration& operator=(const Registration&) = delete;

        Registration(Registration&& other) noexcept
            : m_State{ std::move(other.m_State) },
              m_RegistrationId{ std::exchange(other.m_RegistrationId, 0) }
        {
        }

        Registration& operator=(Registration&& other) noexcept
        {
            if (this == &other)
                return *this;

            Reset();
            m_State = std::move(other.m_State);
            m_RegistrationId = std::exchange(other.m_RegistrationId, 0);
            return *this;
        }

        void Reset() noexcept
        {
            if (m_RegistrationId == 0)
                return;

            if (const auto state = m_State.lock())
                state->Unregister(m_RegistrationId);

            m_State.reset();
            m_RegistrationId = 0;
        }

        bool IsActive() const noexcept
        {
            return m_RegistrationId != 0 && !m_State.expired();
        }

    private:
        friend class Registry;

        Registration(
            const std::shared_ptr<Detail::RegistryState>& state,
            std::uint64_t registrationId
        )
            : m_State{ state },
              m_RegistrationId{ registrationId }
        {
        }

        std::weak_ptr<Detail::RegistryState> m_State;
        std::uint64_t m_RegistrationId = 0;
    };

    class Registry
    {
    public:
        Registry()
            : m_State{ std::make_shared<Detail::RegistryState>() }
        {
        }

        Registry(const Registry&) = delete;
        Registry& operator=(const Registry&) = delete;
        Registry(Registry&&) = delete;
        Registry& operator=(Registry&&) = delete;

        Registration Register(SettingBase& setting)
        {
            const std::string& identifier = setting.GetIdentifier();

            if (m_State->Settings.contains(identifier))
                throw std::invalid_argument{ "A setting with this identifier is already registered." };

            for (const auto& [registeredIdentifier, entry] : m_State->Settings)
            {
                if (entry.Setting == &setting)
                    throw std::invalid_argument{ "The setting is already registered in this registry." };
            }

            const std::uint64_t registrationId = m_State->NextRegistrationId++;
            m_State->Settings.emplace(
                identifier,
                Detail::RegistryState::Entry{
                    &setting,
                    setting.GetCategoryPath(),
                    registrationId
                }
            );

            return Registration{ m_State, registrationId };
        }

        bool Contains(std::string_view identifier) const
        {
            return m_State->Settings.find(identifier) != m_State->Settings.end();
        }

        SettingBase* Find(std::string_view identifier) noexcept
        {
            const auto iterator = m_State->Settings.find(identifier);
            return iterator == m_State->Settings.end() ? nullptr : iterator->second.Setting;
        }

        const SettingBase* Find(std::string_view identifier) const noexcept
        {
            const auto iterator = m_State->Settings.find(identifier);
            return iterator == m_State->Settings.end() ? nullptr : iterator->second.Setting;
        }

        template <typename T>
        std::optional<T> Get(std::string_view identifier) const
        {
            const SettingBase* setting = Find(identifier);
            if (!setting || setting->GetType() != typeid(T))
                return std::nullopt;

            return std::any_cast<T>(setting->GetValue());
        }

        bool Set(std::string_view identifier, const std::any& value)
        {
            SettingBase* setting = Find(identifier);
            return setting && setting->SetValue(value);
        }

        bool Apply(std::string_view identifier)
        {
            SettingBase* setting = Find(identifier);
            if (!setting)
                return false;

            setting->Apply();
            return true;
        }

        void ApplyAll()
        {
            std::vector<std::string> identifiers;
            identifiers.reserve(m_State->Settings.size());

            for (const auto& [identifier, entry] : m_State->Settings)
                identifiers.push_back(identifier);

            for (const std::string& identifier : identifiers)
            {
                if (SettingBase* setting = Find(identifier))
                    setting->Apply();
            }
        }

        void SetCategoryMetadata(std::string path, CategoryMetadata metadata)
        {
            if (!Detail::IsValidPath(path))
                throw std::invalid_argument{ "The category path is invalid." };

            m_State->ExplicitCategories.insert_or_assign(std::move(path), std::move(metadata));
        }

        bool RemoveCategory(std::string_view path)
        {
            return m_State->ExplicitCategories.erase(std::string{ path }) != 0;
        }

        std::vector<std::string> GetSettingIdentifiers() const
        {
            std::vector<std::string> identifiers;
            identifiers.reserve(m_State->Settings.size());

            for (const auto& [identifier, entry] : m_State->Settings)
                identifiers.push_back(identifier);

            return identifiers;
        }

        std::vector<std::string> GetRootSettingIdentifiers() const
        {
            std::vector<std::string> identifiers;

            for (const auto& [identifier, entry] : m_State->Settings)
            {
                if (entry.CategoryPath.empty())
                    identifiers.push_back(identifier);
            }

            return identifiers;
        }

        std::vector<CategoryNode> GetCategories() const
        {
            std::map<std::string, CategoryNode, std::less<>> nodes;

            const auto ensurePath = [&nodes](const std::string& path)
            {
                std::size_t position = 0;

                while (position < path.size())
                {
                    const std::size_t separator = path.find('.', position);
                    const std::size_t end = separator == std::string::npos ? path.size() : separator;
                    const std::string currentPath = path.substr(0, end);
                    nodes.try_emplace(currentPath, CategoryNode{ currentPath });
                    position = end + 1;
                }
            };

            for (const auto& [identifier, entry] : m_State->Settings)
            {
                if (entry.CategoryPath.empty())
                    continue;

                ensurePath(entry.CategoryPath);
                nodes[entry.CategoryPath].SettingIdentifiers.push_back(identifier);
            }

            for (const auto& [path, metadata] : m_State->ExplicitCategories)
            {
                ensurePath(path);
                nodes[path].Metadata = metadata;
                nodes[path].HasMetadata = true;
            }

            std::map<std::string, std::vector<std::string>, std::less<>> childPaths;
            for (const auto& [path, node] : nodes)
            {
                const std::size_t separator = path.rfind('.');
                if (separator != std::string::npos)
                    childPaths[path.substr(0, separator)].push_back(path);
            }

            const auto buildNode = [&nodes, &childPaths](const std::string& path, const auto& self) -> CategoryNode
            {
                CategoryNode result = nodes.at(path);
                const auto children = childPaths.find(path);

                if (children != childPaths.end())
                {
                    for (const std::string& childPath : children->second)
                        result.Children.push_back(self(childPath, self));
                }

                return result;
            };

            std::vector<CategoryNode> roots;
            for (const auto& [path, node] : nodes)
            {
                if (path.find('.') == std::string::npos)
                    roots.push_back(buildNode(path, buildNode));
            }

            const auto sortNodes = [](std::vector<CategoryNode>& categories, const auto& self) -> void
            {
                std::sort(
                    categories.begin(),
                    categories.end(),
                    [](const CategoryNode& left, const CategoryNode& right)
                    {
                        const bool leftOrdered = left.HasMetadata && left.Metadata.Order.has_value();
                        const bool rightOrdered = right.HasMetadata && right.Metadata.Order.has_value();

                        if (leftOrdered != rightOrdered)
                            return leftOrdered;

                        if (leftOrdered && left.Metadata.Order != right.Metadata.Order)
                            return left.Metadata.Order < right.Metadata.Order;

                        return left.Path < right.Path;
                    }
                );

                for (auto& category : categories)
                    self(category.Children, self);
            };

            sortNodes(roots, sortNodes);
            return roots;
        }

    private:
        std::shared_ptr<Detail::RegistryState> m_State;
    };
}
