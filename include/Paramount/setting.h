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
        virtual std::optional<bool> GetDirtyState() const = 0;
        virtual void MarkSaved() = 0;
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
        using Validator = std::function<std::optional<std::string>(const T&)>;

        Setting(std::string identifier, const T& defaultValue)
            : SettingBase{ std::move(identifier) },
              m_DefaultValue{ defaultValue },
              m_Value{ m_DefaultValue },
              m_SavedValue{ std::make_unique<T>(m_DefaultValue) }
        {
        }

        Setting(std::string identifier, T&& defaultValue)
            : SettingBase{ std::move(identifier) },
              m_DefaultValue{ std::move_if_noexcept(defaultValue) },
              m_Value{ m_DefaultValue },
              m_SavedValue{ std::make_unique<T>(m_DefaultValue) }
        {
        }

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

        const T& Get() const noexcept
        {
            return m_Value;
        }

        const T& GetDefault() const noexcept
        {
            return m_DefaultValue;
        }

        bool IsModified() const
            requires Detail::EqualityComparable<T>
        {
            return !(m_Value == m_DefaultValue);
        }

        bool IsDirty() const
            requires Detail::EqualityComparable<T>
        {
            return !(m_Value == *m_SavedValue);
        }

        void MarkSaved() override
        {
            auto savedValue = std::make_unique<T>(m_Value);
            m_SavedValue.swap(savedValue);
        }

        std::optional<bool> GetDirtyState() const override
        {
            if constexpr (Detail::EqualityComparable<T>)
                return IsDirty();

            return std::nullopt;
        }

        void SetValidator(Validator validator)
        {
            if (!validator)
                throw std::invalid_argument{ "A setting validator cannot be empty." };

            auto candidate = std::make_shared<Validator>(std::move(validator));
            ValidateValue(*candidate, m_DefaultValue);
            ValidateValue(*candidate, m_Value);

            m_Validator = std::move(candidate);
        }

        void ClearValidator() noexcept
        {
            m_Validator.reset();
        }

        bool HasValidator() const noexcept
        {
            return static_cast<bool>(m_Validator);
        }

        bool Set(const T& value)
        {
            return SetImpl(value);
        }

        bool Set(T&& value)
        {
            return SetImpl(std::move_if_noexcept(value));
        }

        bool Reset()
        {
            return Set(m_DefaultValue);
        }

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
                (*callback.second)(currentValue);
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
