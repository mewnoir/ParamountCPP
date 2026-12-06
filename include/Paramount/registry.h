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
    /**
     * @brief Stores one setting value as part of a Registry snapshot.
     *
     * The identifier selects the target setting during restoration. The value
     * is type-erased with std::any and must contain the exact registered value
     * type.
     */
    struct SettingSnapshotEntry
    {
        /** @brief Identifier of the setting represented by this entry. */
        std::string Identifier;

        /** @brief Captured value of the setting. */
        std::any Value;
    };

    /**
     * @brief Captures the values of a Registry's registered settings.
     *
     * Entries are produced in identifier order. A snapshot owns copies of the
     * captured values and does not keep settings or a Registry alive.
     */
    struct RegistrySnapshot
    {
        /** @brief Captured setting entries. */
        std::vector<SettingSnapshotEntry> Entries;
    };

    /**
     * @brief Reports the saved-state comparison for one registered setting.
     *
     * IsDirty is std::nullopt when the setting's value type does not support
     * equality comparison.
     */
    struct SettingDirtyState
    {
        /** @brief Identifier of the setting. */
        std::string Identifier;

        /** @brief Dirty state, or std::nullopt when comparison is unavailable. */
        std::optional<bool> IsDirty;
    };

    /**
     * @brief Describes the outcome of a Registry snapshot restoration.
     */
    enum class SnapshotRestoreStatus
    {
        /** @brief Every snapshot entry was accepted and restored. */
        Success,

        /** @brief An entry refers to an identifier not registered in the Registry. */
        MissingSetting,

        /** @brief An entry's std::any value has a different type from its setting. */
        TypeMismatch,

        /** @brief The snapshot contains the same identifier more than once. */
        DuplicateIdentifier,

        /** @brief A target registration changed after preflight validation. */
        RegistrationChanged
    };

    /**
     * @brief Result returned by Registry::RestoreSnapshot.
     *
     * A failed result identifies the first detected failure. RestoredCount can
     * be non-zero when a registration changes during the mutation phase.
     */
    struct SnapshotRestoreResult
    {
        /** @brief Overall restoration status. */
        SnapshotRestoreStatus Status = SnapshotRestoreStatus::Success;

        /** @brief Number of entries successfully processed before completion or failure. */
        std::size_t RestoredCount = 0;

        /** @brief Identifier associated with the failure, or empty on success. */
        std::string FailedIdentifier;

        /**
         * @brief Checks whether restoration completed successfully.
         */
        bool Succeeded() const noexcept
        {
            return Status == SnapshotRestoreStatus::Success;
        }
    };

    /**
     * @brief Optional presentation metadata for a setting category.
     *
     * Metadata is owned by a Registry and does not alter setting identifiers
     * or category paths.
     */
    struct CategoryMetadata
    {
        /** @brief Human-readable category name. */
        std::string DisplayName;

        /** @brief Optional description for the category. */
        std::string Description;

        /** @brief Optional ordering value used when presenting sibling categories. */
        std::optional<int> Order;
    };

    /**
     * @brief A hierarchical category node returned by Registry::GetCategories.
     *
     * Nodes may be inferred from setting category paths and may also carry
     * explicitly registered metadata.
     */
    struct CategoryNode
    {
        /** @brief Full dot-separated category path. */
        std::string Path;

        /** @brief Display metadata for this category. */
        CategoryMetadata Metadata;

        /** @brief True when explicit metadata exists for this node. */
        bool HasMetadata = false;

        /** @brief Identifiers of settings assigned directly to this category. */
        std::vector<std::string> SettingIdentifiers;

        /** @brief Child categories. */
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

    /**
     * @brief RAII token representing one setting registration.
     *
     * Destroying or resetting an active token unregisters its setting. Tokens
     * are movable but not copyable. A token does not own either the setting or
     * the Registry.
     *
     * The referenced Setting must outlive its registration and any Registry
     * operation that may access it.
     */
    class Registration
    {
    public:
        /** @brief Creates an inactive registration token. */
        Registration() = default;

        /** @brief Unregisters the setting when this token is active. */
        ~Registration()
        {
            Reset();
        }

        Registration(const Registration&) = delete;
        Registration& operator=(const Registration&) = delete;

        /** @brief Transfers registration responsibility from another token. */
        Registration(Registration&& other) noexcept
            : m_State{ std::move(other.m_State) },
              m_RegistrationId{ std::exchange(other.m_RegistrationId, 0) }
        {
        }

        /**
         * @brief Unregisters the current token and takes ownership of another token.
         * @param other Token whose registration responsibility is transferred.
         * @return This token.
         */
        Registration& operator=(Registration&& other) noexcept
        {
            if (this == &other)
                return *this;

            Reset();
            m_State = std::move(other.m_State);
            m_RegistrationId = std::exchange(other.m_RegistrationId, 0);
            return *this;
        }

        /**
         * @brief Unregisters the associated setting, if the Registry still exists.
         *
         * This operation is safe to call more than once. It leaves the token
         * inactive.
         */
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

        /**
         * @brief Checks whether this token still refers to a live Registry registration.
         */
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

    /**
     * @brief Non-owning runtime registry for typed application settings.
     *
     * A Registry associates setting identifiers with externally owned
     * SettingBase objects. Identifiers must be unique within each Registry;
     * separate Registry instances maintain independent registration sets.
     *
     * Keep every registered Setting alive while it is registered and while
     * Registry operations may access it. Keep each returned Registration token
     * alive for as long as the setting should remain registered.
     *
     * Registry is neither copyable nor movable. Destroying it invalidates its
     * outstanding Registration tokens without requiring those tokens to be
     * destroyed first.
     */
    class Registry
    {
    public:
        /** @brief Creates an empty Registry. */
        Registry()
            : m_State{ std::make_shared<Detail::RegistryState>() }
        {
        }

        Registry(const Registry&) = delete;
        Registry& operator=(const Registry&) = delete;
        Registry(Registry&&) = delete;
        Registry& operator=(Registry&&) = delete;

        /**
         * @brief Registers a setting and returns its RAII registration token.
         *
         * The Registry stores a non-owning reference. The returned token must
         * be retained; destroying it unregisters the setting.
         *
         * @param setting Setting object to register.
         * @return Movable token controlling the registration lifetime.
         * @throws std::invalid_argument If the identifier is already registered
         * or the same setting object is already registered in this Registry.
         * @throws std::overflow_error If registration identifiers are exhausted.
         */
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

        /**
         * @brief Checks whether an identifier is registered.
         * @param identifier Setting identifier.
         */
        bool Contains(std::string_view identifier) const
        {
            return m_State->Settings.find(identifier) != m_State->Settings.end();
        }

        /**
         * @brief Finds a registered setting by identifier.
         *
         * The returned pointer is non-owning and remains valid only while the
         * setting object remains alive. A missing identifier returns nullptr.
         */
        SettingBase* Find(std::string_view identifier) noexcept
        {
            const auto iterator = m_State->Settings.find(identifier);
            return iterator == m_State->Settings.end() ? nullptr : iterator->second.Setting;
        }

        /** @brief Const overload of Find. */
        const SettingBase* Find(std::string_view identifier) const noexcept
        {
            const auto iterator = m_State->Settings.find(identifier);
            return iterator == m_State->Settings.end() ? nullptr : iterator->second.Setting;
        }

        /**
         * @brief Retrieves a setting value using an exact C++ type.
         *
         * @tparam T Expected value type.
         * @param identifier Setting identifier.
         * @return A copy of the value, or std::nullopt if the identifier is
         * missing, the type does not match, or the registration changes during
         * the lookup.
         */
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

        /**
         * @brief Assigns a type-erased value to a registered setting.
         *
         * @param identifier Setting identifier.
         * @param value Value whose contained type must exactly match the setting.
         * @return true when the setting exists and accepts the value; false
         * when the identifier is missing or the type does not match.
         * Validation and change callback exceptions propagate.
         */
        bool Set(std::string_view identifier, const std::any& value)
        {
            SettingBase* setting = Find(identifier);
            return setting && setting->SetValue(value);
        }

        /**
         * @brief Captures the current values of all registered settings.
         *
         * The resulting entries are ordered by identifier. Values are copied
         * into the snapshot, which can outlive the Registry and its settings.
         */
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

        /**
         * @brief Restores one setting from a snapshot entry.
         *
         * @param entry Entry containing the target identifier and value.
         * @return true when the identifier exists and the value type matches;
         * false otherwise.
         * Validation and change callback exceptions propagate.
         */
        bool RestoreValue(const SettingSnapshotEntry& entry)
        {
            SettingBase* setting = Find(entry.Identifier);
            return setting && setting->SetValue(entry.Value);
        }

        /**
         * @brief Restores a collection of setting values after preflight checks.
         *
         * All identifiers, duplicate entries, and value types are checked
         * before mutation begins. If preflight succeeds, entries are applied
         * in snapshot order. A registration change during restoration can
         * produce a partial result. Exceptions from validators or callbacks
         * propagate and can also leave earlier entries restored.
         *
         * @param snapshot Snapshot containing values to restore.
         * @return Detailed status, restored entry count, and failed identifier.
         */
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

        /**
         * @brief Retrieves the saved-state comparison for every registered setting.
         *
         * Entries are ordered by identifier. IsDirty is std::nullopt for value
         * types that do not support equality comparison.
         */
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

        /**
         * @brief Marks one registered setting's current value as saved.
         * @param identifier Setting identifier.
         * @return true if the setting exists; false otherwise.
         */
        bool MarkSaved(std::string_view identifier)
        {
            SettingBase* setting = Find(identifier);
            if (!setting)
                return false;

            setting->MarkSaved();
            return true;
        }

        /**
         * @brief Applies one registered setting by invoking its apply callbacks.
         * @param identifier Setting identifier.
         * @return true if the setting exists; false otherwise.
         * Callback exceptions propagate.
         */
        bool Apply(std::string_view identifier)
        {
            SettingBase* setting = Find(identifier);
            if (!setting)
                return false;

            setting->Apply();
            return true;
        }

        /**
         * @brief Applies every setting registered when iteration begins.
         *
         * Settings are visited in identifier order. Registrations removed or
         * replaced before their turn are skipped. Callback exceptions propagate
         * and stop the operation.
         */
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

        /**
         * @brief Adds or replaces explicit metadata for a category path.
         *
         * Metadata may be defined even when no setting currently belongs to
         * the category. Parent category nodes are inferred when queried.
         *
         * @param path Dot-separated category path.
         * @param metadata Display metadata and optional sibling ordering.
         * @throws std::invalid_argument If the category path is invalid.
         */
        void SetCategoryMetadata(std::string path, CategoryMetadata metadata)
        {
            if (!Detail::IsValidPath(path))
                throw std::invalid_argument{ "The category path is invalid." };

            m_State->ExplicitCategories.insert_or_assign(std::move(path), std::move(metadata));
        }

        /**
         * @brief Removes explicit metadata associated with a category.
         * @param path Dot-separated category path.
         * @return true if explicit metadata was removed; false otherwise.
         */
        bool RemoveCategory(std::string_view path)
        {
            return m_State->ExplicitCategories.erase(std::string{ path }) != 0;
        }

        /**
         * @brief Returns all registered setting identifiers in sorted order.
         */
        std::vector<std::string> GetSettingIdentifiers() const
        {
            std::vector<std::string> identifiers;
            identifiers.reserve(m_State->Settings.size());

            for (const auto& [identifier, entry] : m_State->Settings)
                identifiers.push_back(identifier);

            return identifiers;
        }

        /**
         * @brief Returns identifiers of settings that have no category.
         */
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

        /**
         * @brief Builds the hierarchical category tree for registered settings.
         *
         * Categories are inferred from setting paths and explicit metadata.
         * Siblings with an explicit Order are listed first in ascending order;
         * remaining ties are resolved by category path.
         */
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
