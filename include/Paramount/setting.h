#pragma once

#include <algorithm>
#include <any>
#include <concepts>
#include <cstdint>
#include <functional>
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
        inline std::uint64_t AllocateMonotonicId(
            std::uint64_t& nextId,
            const char* exhaustedMessage
        )
        {
            if (nextId == 0)
                throw std::overflow_error{ exhaustedMessage };

            return nextId++;
        }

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

    /**
     * @brief Provides the common runtime interface for a setting.
     *
     * SettingBase exposes setting identity, category information, type
     * information, and type-erased operations to Registry. Applications
     * normally declare Setting<T> objects instead of deriving from this class.
     *
     * Setting objects are externally owned. A Registry stores non-owning
     * references, so each setting must remain alive while it is registered
     * and while registry operations may access it.
     */
    class SettingBase
    {
    public:
        /**
         * @brief Creates a setting with an identifier and optional category.
         *
         * @param identifier Unique setting identifier within a Registry.
         * @param category Optional explicit category path. When omitted, the
         * category is inferred from the identifier's prefix before its final
         * dot.
         * @throws std::invalid_argument If the identifier or category path is
         * invalid.
         */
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

        /**
         * @brief Returns the immutable identifier assigned to this setting.
         */
        const std::string& GetIdentifier() const noexcept
        {
            return m_Identifier;
        }

        /**
         * @brief Returns the effective category path.
         *
         * An explicit category takes precedence. Otherwise, the category is
         * inferred from the identifier prefix before its final dot. An empty
         * result indicates a root-level setting.
         */
        const std::string& GetCategoryPath() const noexcept
        {
            return m_ExplicitCategory ? *m_ExplicitCategory : m_AutomaticCategory;
        }

        /**
         * @brief Returns the exact C++ value type used by this setting.
         */
        virtual std::type_index GetType() const noexcept = 0;

        /**
         * @brief Returns the current value through type-erased storage.
         *
         * @return A copy of the current value stored in std::any.
         */
        virtual std::any GetValue() const = 0;

        /**
         * @brief Assigns a value through type-erased storage.
         *
         * @param value Value whose contained type must exactly match the
         * setting's value type.
         * @return true when the contained type matches and the assignment is
         * accepted; false when the type does not match.
         *
         * Validation and change callbacks follow the same behavior as the
         * typed Setting<T>::Set operation and may throw.
         */
        virtual bool SetValue(const std::any& value) = 0;

        /**
         * @brief Returns the saved-state comparison when supported.
         *
         * @return true or false for equality-comparable value types, or
         * std::nullopt when the value type cannot be compared for equality.
         */
        virtual std::optional<bool> GetDirtyState() const = 0;

        /**
         * @brief Replaces the saved baseline with the current value.
         */
        virtual void MarkSaved() = 0;

        /**
         * @brief Invokes the setting's registered apply callbacks.
         */
        virtual void Apply() = 0;

    private:
        std::string m_Identifier;
        std::optional<std::string> m_ExplicitCategory;
        std::string m_AutomaticCategory;
    };

    /**
     * @brief Stores a typed application setting with validation and callbacks.
     *
     * A setting keeps its default value, current value, and saved baseline.
     * It can be used directly or registered with one or more Registry
     * instances. Registries do not own settings.
     *
     * Values must be copy constructible and copy assignable. Equality-based
     * modification and dirty-state queries are available only when T supports
     * equality comparison.
     *
     * @tparam T Stored value type.
     */
    template <typename T>
    class Setting final : public SettingBase
    {
        static_assert(std::is_copy_constructible_v<T>, "Setting values must be copy constructible.");
        static_assert(std::is_copy_assignable_v<T>, "Setting values must be copy assignable.");

    public:
        using ValueType = T;

        /** @brief Callback invoked after the stored value changes. */
        using ChangeCallback = std::function<void(const T&, const T&)>;

        /** @brief Callback invoked when the setting is explicitly applied. */
        using ApplyCallback = std::function<void(const T&)>;

        /**
         * @brief Validates a candidate value.
         *
         * Return std::nullopt to accept the value, or an error message to
         * reject it. An empty error message is replaced with a generic
         * validation error.
         */
        using Validator = std::function<std::optional<std::string>(const T&)>;

        /**
         * @brief Creates a setting with a copied default value.
         * @param identifier Unique setting identifier within a Registry.
         * @param defaultValue Initial and default value.
         */
        Setting(std::string identifier, const T& defaultValue)
            : SettingBase{ std::move(identifier) },
              m_DefaultValue{ defaultValue },
              m_Value{ m_DefaultValue },
              m_SavedValue{ std::make_unique<T>(m_DefaultValue) }
        {
        }

        /**
         * @brief Creates a setting with a moved default value when possible.
         * @param identifier Unique setting identifier within a Registry.
         * @param defaultValue Initial and default value.
         */
        Setting(std::string identifier, T&& defaultValue)
            : SettingBase{ std::move(identifier) },
              m_DefaultValue{ std::move_if_noexcept(defaultValue) },
              m_Value{ m_DefaultValue },
              m_SavedValue{ std::make_unique<T>(m_DefaultValue) }
        {
        }

        /**
         * @brief Creates a setting with an explicit category and copied default.
         * @param identifier Unique setting identifier within a Registry.
         * @param defaultValue Initial and default value.
         * @param categoryPath Explicit category path.
         */
        Setting(
            std::string identifier,
            const T& defaultValue,
            std::string categoryPath
        )
            : SettingBase{ std::move(identifier), std::move(categoryPath) },
              m_DefaultValue{ defaultValue },
              m_Value{ m_DefaultValue },
              m_SavedValue{ std::make_unique<T>(m_DefaultValue) }
        {
        }

        /**
         * @brief Creates a setting with an explicit category and movable default.
         * @param identifier Unique setting identifier within a Registry.
         * @param defaultValue Initial and default value.
         * @param categoryPath Explicit category path.
         */
        Setting(
            std::string identifier,
            T&& defaultValue,
            std::string categoryPath
        )
            : SettingBase{ std::move(identifier), std::move(categoryPath) },
              m_DefaultValue{ std::move_if_noexcept(defaultValue) },
              m_Value{ m_DefaultValue },
              m_SavedValue{ std::make_unique<T>(m_DefaultValue) }
        {
        }

        /**
         * @brief Returns the current value.
         * @return A const reference to the stored value.
         */
        const T& Get() const noexcept
        {
            return m_Value;
        }

        /**
         * @brief Returns the original default value.
         * @return A const reference to the default value.
         */
        const T& GetDefault() const noexcept
        {
            return m_DefaultValue;
        }

        /**
         * @brief Checks whether the current value differs from its default.
         *
         * This operation is available only when T supports equality comparison.
         */
        bool IsModified() const
            requires Detail::EqualityComparable<T>
        {
            return !(m_Value == m_DefaultValue);
        }

        /**
         * @brief Checks whether the current value differs from its saved baseline.
         *
         * This operation is available only when T supports equality comparison.
         */
        bool IsDirty() const
            requires Detail::EqualityComparable<T>
        {
            return !(m_Value == *m_SavedValue);
        }

        /**
         * @brief Marks the current value as the new saved baseline.
         *
         * This does not change the default value or invoke apply callbacks.
         */
        void MarkSaved() override
        {
            auto savedValue = std::make_unique<T>(m_Value);
            m_SavedValue.swap(savedValue);
        }

        /**
         * @brief Returns the dirty state when T supports equality comparison.
         */
        std::optional<bool> GetDirtyState() const override
        {
            if constexpr (Detail::EqualityComparable<T>)
                return IsDirty();

            return std::nullopt;
        }

        /**
         * @brief Installs a validator and validates the default and current values.
         *
         * The validator is installed only after both existing values pass.
         *
         * @param validator Callable returning std::nullopt to accept a value or
         * an error message to reject it.
         * @throws std::invalid_argument If the callback is empty or either
         * existing value is rejected.
         */
        void SetValidator(Validator validator)
        {
            if (!validator)
                throw std::invalid_argument{ "A setting validator cannot be empty." };

            auto candidate = std::make_shared<Validator>(std::move(validator));
            ValidateValue(*candidate, m_DefaultValue);
            ValidateValue(*candidate, m_Value);

            m_Validator = std::move(candidate);
        }

        /**
         * @brief Removes the current validator.
         */
        void ClearValidator() noexcept
        {
            m_Validator.reset();
        }

        /**
         * @brief Checks whether a validator is installed.
         */
        bool HasValidator() const noexcept
        {
            return static_cast<bool>(m_Validator);
        }

        /**
         * @brief Assigns a new value by copy.
         *
         * Validation runs before mutation. If T is equality comparable, an
         * equal value is ignored and no change callback is invoked.
         *
         * @param value Candidate value.
         * @return true if the stored value changed; false if T supports
         * equality comparison and an equal value was already stored. For
         * non-comparable types, the value is assigned and true is returned.
         * @throws std::invalid_argument If the validator rejects the value.
         * Change callback exceptions propagate after the new value has been stored.
         */
        bool Set(const T& value)
        {
            return SetImpl(value);
        }

        /**
         * @brief Assigns a new value, moving it when safe.
         *
         * @param value Candidate value.
         * @return true if the stored value changed; false if T supports
         * equality comparison and an equal value was already stored. For
         * non-comparable types, the value is assigned and true is returned.
         * @throws std::invalid_argument If the validator rejects the value.
         * Change callback exceptions propagate after the new value has been stored.
         */
        bool Set(T&& value)
        {
            return SetImpl(std::move_if_noexcept(value));
        }

        /**
         * @brief Restores the default value through Set.
         *
         * Validation and change callbacks are applied as for any other value
         * assignment.
         * @return true if the stored value changed; false otherwise.
         */
        bool Reset()
        {
            return Set(m_DefaultValue);
        }

        /**
         * @brief Registers a callback for changes to the stored value.
         *
         * The callback receives the previous value followed by the new value.
         * It runs after the new value has been stored. Callbacks are invoked
         * synchronously by Set and Reset.
         *
         * @param callback Non-empty callback.
         * @return Identifier used to remove this callback.
         * @throws std::invalid_argument If the callback is empty.
         * @throws std::overflow_error If callback identifiers are exhausted.
         */
        std::uint64_t AddOnChanged(ChangeCallback callback)
        {
            if (!callback)
                throw std::invalid_argument{ "A change callback cannot be empty." };

            const std::uint64_t callbackId = Detail::AllocateMonotonicId(
                m_NextCallbackId,
                "Setting callback identifiers are exhausted."
            );
            m_Callbacks.emplace_back(
                callbackId,
                std::make_shared<ChangeCallback>(std::move(callback))
            );
            return callbackId;
        }

        /**
         * @brief Removes a previously registered change callback.
         * @param callbackId Identifier returned by AddOnChanged.
         * @return true if a callback was removed; false if the identifier was
         * not found.
         */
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

        /**
         * @brief Registers a callback invoked when this setting is applied.
         *
         * Apply callbacks receive the current value. They are not invoked by
         * Set or Reset; call Apply directly or use Registry::Apply or
         * Registry::ApplyAll.
         *
         * @param callback Non-empty callback.
         * @return Identifier used to remove this callback.
         * @throws std::invalid_argument If the callback is empty.
         * @throws std::overflow_error If callback identifiers are exhausted.
         */
        std::uint64_t AddOnApply(ApplyCallback callback)
        {
            if (!callback)
                throw std::invalid_argument{ "An apply callback cannot be empty." };

            const std::uint64_t callbackId = Detail::AllocateMonotonicId(
                m_NextCallbackId,
                "Setting callback identifiers are exhausted."
            );
            m_ApplyCallbacks.emplace_back(
                callbackId,
                std::make_shared<ApplyCallback>(std::move(callback))
            );
            return callbackId;
        }

        /**
         * @brief Removes a previously registered apply callback.
         * @param callbackId Identifier returned by AddOnApply.
         * @return true if a callback was removed; false if the identifier was
         * not found.
         */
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

        /**
         * @brief Invokes all registered apply callbacks with the current value.
         *
         * The callback list and current value are copied before invocation, so
         * changes to callback registration during invocation affect later calls.
         * Callback exceptions propagate to the caller.
         */
        void Apply() override
        {
            const T currentValue = m_Value;
            const auto callbacks = m_ApplyCallbacks;

            for (const auto& callback : callbacks)
                (*callback.second)(currentValue);
        }

        /**
         * @brief Returns the exact C++ type of the stored value.
         */
        std::type_index GetType() const noexcept override
        {
            return typeid(T);
        }

        /**
         * @brief Returns the current value through type-erased storage.
         */
        std::any GetValue() const override
        {
            return m_Value;
        }

        /**
         * @brief Assigns a value through type-erased storage.
         *
         * @param value Value containing an object of exactly type T.
         * @return true when the type matches; false otherwise.
         * @throws std::invalid_argument If the installed validator rejects the
         * value. Exceptions thrown by change callbacks propagate.
         */
        bool SetValue(const std::any& value) override
        {
            const T* typedValue = std::any_cast<T>(&value);
            if (!typedValue)
                return false;

            Set(*typedValue);
            return true;
        }

    private:
        bool SetImpl(T value)
        {
            ValidateValue(value);

            if constexpr (Detail::EqualityComparable<T>)
            {
                if (m_Value == value)
                    return false;
            }

            T previousValue = m_Value;
            T currentValue = value;
            const auto callbacks = m_Callbacks;

            if constexpr (std::is_nothrow_move_assignable_v<T>)
                m_Value = std::move(value);
            else
                m_Value = value;

            for (const auto& callback : callbacks)
                (*callback.second)(previousValue, currentValue);

            return true;
        }

        static void ValidateValue(const Validator& validator, const T& value)
        {
            const std::optional<std::string> error = validator(value);
            if (!error)
                return;

            if (error->empty())
                throw std::invalid_argument{ "The setting value was rejected by its validator." };

            throw std::invalid_argument{ *error };
        }

        void ValidateValue(const T& value) const
        {
            const std::shared_ptr<Validator> validator = m_Validator;
            if (validator)
                ValidateValue(*validator, value);
        }

        T m_DefaultValue;
        T m_Value;
        std::unique_ptr<T> m_SavedValue;
        std::uint64_t m_NextCallbackId = 1;
        std::vector<std::pair<std::uint64_t, std::shared_ptr<ChangeCallback>>> m_Callbacks;
        std::vector<std::pair<std::uint64_t, std::shared_ptr<ApplyCallback>>> m_ApplyCallbacks;
        std::shared_ptr<Validator> m_Validator;
    };


}
