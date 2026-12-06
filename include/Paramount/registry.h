#pragma once

#include <Paramount/setting.h>

#include <algorithm>
#include <any>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Paramount
{
    struct SettingSnapshotEntry
    {
        std::string Identifier;
        std::any Value;
    };

    struct RegistrySnapshot
    {
        std::vector<SettingSnapshotEntry> Entries;
    };

    struct SettingDirtyState
    {
        std::string Identifier;
        std::optional<bool> IsDirty;
    };

    enum class SnapshotRestoreStatus
    {
        Success,
        MissingSetting,
        TypeMismatch,
        DuplicateIdentifier,
        RegistrationChanged
    };

    struct SnapshotRestoreResult
    {
        SnapshotRestoreStatus Status = SnapshotRestoreStatus::Success;
        std::size_t RestoredCount = 0;
        std::string FailedIdentifier;

        bool Succeeded() const noexcept
        {
            return Status == SnapshotRestoreStatus::Success;
        }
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

            std::uint64_t AllocateRegistrationId()
            {
                return AllocateMonotonicId(
                    NextRegistrationId,
                    "Registry registration identifiers are exhausted."
                );
            }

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
            if (m_RegistrationId != 0)
            {
                if (const auto state = m_State.lock())
                    state->Unregister(m_RegistrationId);
            }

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

            const std::uint64_t registrationId = m_State->AllocateRegistrationId();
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
            std::uint64_t registrationId = 0;
            const SettingBase* setting = nullptr;

            {
                const auto iterator = m_State->Settings.find(identifier);
                if (iterator == m_State->Settings.end())
                    return std::nullopt;

                registrationId = iterator->second.RegistrationId;
                setting = iterator->second.Setting;
            }

            if (setting->GetType() != typeid(T))
                return std::nullopt;

            bool registrationIsCurrent = false;

            {
                const auto typedRegistration = m_State->Settings.find(identifier);
                registrationIsCurrent = typedRegistration != m_State->Settings.end()
                    && typedRegistration->second.RegistrationId == registrationId;
            }

            if (!registrationIsCurrent)
                return std::nullopt;

            const std::any value = setting->GetValue();
            const T* typedValue = std::any_cast<T>(&value);
            if (!typedValue)
                return std::nullopt;

            std::optional<T> result{ std::in_place, *typedValue };

            const auto current = m_State->Settings.find(identifier);
            if (current == m_State->Settings.end()
                || current->second.RegistrationId != registrationId)
            {
                return std::nullopt;
            }

            return result;
        }

        bool Set(std::string_view identifier, const std::any& value)
        {
            SettingBase* setting = Find(identifier);
            return setting && setting->SetValue(value);
        }

        RegistrySnapshot GetSnapshot() const
        {
            const auto registrations = CaptureRegistrations();

            RegistrySnapshot snapshot;
            snapshot.Entries.reserve(registrations.size());

            for (const auto& [identifier, registrationId] : registrations)
            {
                const SettingBase* setting = nullptr;

                {
                    const auto iterator = m_State->Settings.find(identifier);
                    if (iterator == m_State->Settings.end()
                        || iterator->second.RegistrationId != registrationId)
                    {
                        continue;
                    }

                    setting = iterator->second.Setting;
                }

                std::any value = setting->GetValue();

                const auto current = m_State->Settings.find(identifier);
                if (current == m_State->Settings.end()
                    || current->second.RegistrationId != registrationId)
                {
                    continue;
                }

                snapshot.Entries.push_back(
                    SettingSnapshotEntry{
                        identifier,
                        std::move(value)
                    }
                );
            }

            return snapshot;
        }

        bool RestoreValue(const SettingSnapshotEntry& entry)
        {
            SettingBase* setting = Find(entry.Identifier);
            return setting && setting->SetValue(entry.Value);
        }

        SnapshotRestoreResult RestoreSnapshot(const RegistrySnapshot& snapshot)
        {
            struct RestoreTarget
            {
                const SettingSnapshotEntry* Entry = nullptr;
                std::uint64_t RegistrationId = 0;
            };

            const std::vector<SettingSnapshotEntry> entries = snapshot.Entries;
            std::set<std::string, std::less<>> identifiers;
            std::vector<RestoreTarget> targets;
            targets.reserve(entries.size());

            for (const SettingSnapshotEntry& entry : entries)
            {
                if (!identifiers.insert(entry.Identifier).second)
                {
                    return SnapshotRestoreResult{
                        SnapshotRestoreStatus::DuplicateIdentifier,
                        0,
                        entry.Identifier
                    };
                }

                std::uint64_t registrationId = 0;
                const SettingBase* setting = nullptr;

                {
                    const auto iterator = m_State->Settings.find(entry.Identifier);
                    if (iterator == m_State->Settings.end())
                    {
                        return SnapshotRestoreResult{
                            SnapshotRestoreStatus::MissingSetting,
                            0,
                            entry.Identifier
                        };
                    }

                    registrationId = iterator->second.RegistrationId;
                    setting = iterator->second.Setting;
                }

                if (setting->GetType() != std::type_index{ entry.Value.type() })
                {
                    return SnapshotRestoreResult{
                        SnapshotRestoreStatus::TypeMismatch,
                        0,
                        entry.Identifier
                    };
                }

                targets.push_back(
                    RestoreTarget{
                        &entry,
                        registrationId
                    }
                );
            }

            SnapshotRestoreResult result;

            for (const RestoreTarget& target : targets)
            {
                const std::string& identifier = target.Entry->Identifier;
                SettingBase* setting = nullptr;

                {
                    const auto iterator = m_State->Settings.find(identifier);

                    if (iterator == m_State->Settings.end()
                        || iterator->second.RegistrationId != target.RegistrationId)
                    {
                        return SnapshotRestoreResult{
                            SnapshotRestoreStatus::RegistrationChanged,
                            result.RestoredCount,
                            identifier
                        };
                    }

                    setting = iterator->second.Setting;
                }

                setting->SetValue(target.Entry->Value);
                ++result.RestoredCount;
            }

            return result;
        }

        std::vector<SettingDirtyState> GetDirtyStates() const
        {
            const auto registrations = CaptureRegistrations();

            std::vector<SettingDirtyState> states;
            states.reserve(registrations.size());

            for (const auto& [identifier, registrationId] : registrations)
            {
                const SettingBase* setting = nullptr;

                {
                    const auto iterator = m_State->Settings.find(identifier);
                    if (iterator == m_State->Settings.end()
                        || iterator->second.RegistrationId != registrationId)
                    {
                        continue;
                    }

                    setting = iterator->second.Setting;
                }

                const std::optional<bool> isDirty = setting->GetDirtyState();

                const auto current = m_State->Settings.find(identifier);
                if (current == m_State->Settings.end()
                    || current->second.RegistrationId != registrationId)
                {
                    continue;
                }

                states.push_back(
                    SettingDirtyState{
                        identifier,
                        isDirty
                    }
                );
            }

            return states;
        }

        bool MarkSaved(std::string_view identifier)
        {
            SettingBase* setting = Find(identifier);
            if (!setting)
                return false;

            setting->MarkSaved();
            return true;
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
            std::vector<std::pair<std::string, std::uint64_t>> registrations;
            registrations.reserve(m_State->Settings.size());

            for (const auto& [identifier, entry] : m_State->Settings)
                registrations.emplace_back(identifier, entry.RegistrationId);

            for (const auto& [identifier, registrationId] : registrations)
            {
                SettingBase* setting = nullptr;

                {
                    const auto iterator = m_State->Settings.find(identifier);
                    if (iterator == m_State->Settings.end())
                        continue;

                    if (iterator->second.RegistrationId != registrationId)
                        continue;

                    setting = iterator->second.Setting;
                }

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
        std::vector<std::pair<std::string, std::uint64_t>> CaptureRegistrations() const
        {
            std::vector<std::pair<std::string, std::uint64_t>> registrations;
            registrations.reserve(m_State->Settings.size());

            for (const auto& [identifier, entry] : m_State->Settings)
                registrations.emplace_back(identifier, entry.RegistrationId);

            return registrations;
        }

        std::shared_ptr<Detail::RegistryState> m_State;
    };
}
