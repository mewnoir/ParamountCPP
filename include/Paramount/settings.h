#pragma once

#include <algorithm>
#include <any>
#include <concepts>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeinfo>
#include <type_traits>
#include <utility>
#include <vector>

namespace Paramount
{
    class Category;

    enum class NodeKind
    {
        Category,
        Setting
    };

    class Node
    {
        friend class Category;

    public:
        Node(const Node&) = delete;
        Node& operator=(const Node&) = delete;
        Node& operator=(Node&&) = delete;

        Node(Node&& other) noexcept;
        ~Node();

        const std::string& GetName() const noexcept
        {
            return m_Name;
        }

        const std::string& GetSerializationName() const noexcept
        {
            return m_SerializationName;
        }

        void SetSerializationName(std::string name)
        {
            if (name.empty() || name.find('.') != std::string::npos)
                throw std::invalid_argument{ "A serialization name must be a non-empty path segment." };

            m_SerializationName = std::move(name);
        }

        NodeKind GetKind() const noexcept
        {
            return m_Kind;
        }

    protected:
        Node(
            Category* parent,
            std::string_view name,
            NodeKind kind = NodeKind::Category
        );

        void AdoptParentFrom(Node& other) noexcept;

        Category* m_Parent = nullptr;
        std::string m_Name;
        std::string m_SerializationName;
        NodeKind m_Kind = NodeKind::Category;
    };

    class Category : public Node
    {
    public:
        Category(Category* parent = nullptr, std::string_view name = {});
        ~Category();

        Category(const Category&) = delete;
        Category& operator=(const Category&) = delete;
        Category(Category&&) = delete;
        Category& operator=(Category&&) = delete;

        const std::vector<Node*>& GetChildren() const noexcept
        {
            return m_Children;
        }

    private:
        friend class Node;

        void Add(Node* node);
        void Replace(Node* previous, Node* current) noexcept;
        void Remove(Node* node) noexcept;

        std::vector<Node*> m_Children;
    };

    inline Node::Node(Category* parent, std::string_view name, NodeKind kind)
        : m_Parent(parent),
          m_Name(name),
          m_SerializationName(name),
          m_Kind(kind)
    {
        if (m_Parent)
            m_Parent->Add(this);
    }

    inline Node::Node(Node&& other) noexcept
        : m_Parent(other.m_Parent),
          m_Name(std::move(other.m_Name)),
          m_SerializationName(std::move(other.m_SerializationName)),
          m_Kind(other.m_Kind)
    {
        if (m_Parent)
            m_Parent->Replace(&other, this);

        other.m_Parent = nullptr;
    }

    inline void Node::AdoptParentFrom(Node& other) noexcept
    {
        m_Parent = other.m_Parent;

        if (m_Parent)
            m_Parent->Replace(&other, this);

        other.m_Parent = nullptr;
    }

    inline Node::~Node()
    {
        if (m_Parent)
            m_Parent->Remove(this);
    }

    inline Category::Category(Category* parent, std::string_view name)
        : Node(parent, name, NodeKind::Category)
    {
    }

    inline Category::~Category()
    {
        for (Node* child : m_Children)
        {
            if (child && child->m_Parent == this)
                child->m_Parent = nullptr;
        }

        m_Children.clear();
    }

    inline void Category::Add(Node* node)
    {
        m_Children.push_back(node);
    }

    inline void Category::Replace(Node* previous, Node* current) noexcept
    {
        const auto iterator = std::find(m_Children.begin(), m_Children.end(), previous);

        if (iterator != m_Children.end())
            *iterator = current;
    }

    inline void Category::Remove(Node* node) noexcept
    {
        const auto iterator = std::find(m_Children.begin(), m_Children.end(), node);

        if (iterator != m_Children.end())
            m_Children.erase(iterator);
    }

    class SettingBase : public Node
    {
    public:
        SettingBase(Category* parent, std::string_view name)
            : Node(parent, name, NodeKind::Setting)
        {
        }

        virtual ~SettingBase() = default;

        SettingBase(const SettingBase&) = delete;
        SettingBase& operator=(const SettingBase&) = delete;
        SettingBase(SettingBase&& other)
            : Node(nullptr, other.GetName(), NodeKind::Setting)
        {
            SetSerializationName(other.GetSerializationName());
        }

        SettingBase& operator=(SettingBase&&) = delete;

        virtual std::any GetValue() const = 0;
        virtual bool CanSetValue(const std::any& value) const = 0;
        virtual bool SetValue(const std::any& value) = 0;
        virtual bool SetValidatedValue(const std::any& value) = 0;
        virtual const std::type_info& GetValueType() const noexcept = 0;

    protected:
        void CommitMoveFrom(SettingBase& other) noexcept
        {
            AdoptParentFrom(other);
        }
    };

    namespace Detail
    {
        template <typename T>
        concept EqualityComparable = requires(const T& left, const T& right)
        {
            { left == right } -> std::convertible_to<bool>;
        };
    }

    template <typename T>
    class Setting final : public SettingBase
    {
        static_assert(std::is_copy_constructible_v<T>, "Setting values must be copy constructible.");
        static_assert(std::is_copy_assignable_v<T>, "Setting values must be copy assignable.");

    public:
        using ValueType = T;
        using ChangeCallback = std::function<void(const T&, const T&)>;
        using ApplyCallback = std::function<void(const T&)>;
        using Validator = std::function<bool(const T&)>;

        Setting(Category* parent, std::string_view name, T defaultValue)
            : SettingBase(parent, name),
              m_DefaultValue(std::move_if_noexcept(defaultValue)),
              m_Value(m_DefaultValue),
              m_SavedValue(std::make_unique<T>(m_DefaultValue))
        {
        }

        Setting(Setting&& other)
            : SettingBase(std::move(other)),
              m_DefaultValue(std::move_if_noexcept(other.m_DefaultValue)),
              m_Value(std::move_if_noexcept(other.m_Value)),
              m_SavedValue(std::move(other.m_SavedValue)),
              m_Validator(std::move(other.m_Validator)),
              m_ChangedCallbacks(std::move(other.m_ChangedCallbacks)),
              m_ApplyCallbacks(std::move(other.m_ApplyCallbacks))
        {
            CommitMoveFrom(other);
        }

        Setting(const Setting&) = delete;
        Setting& operator=(const Setting&) = delete;
        Setting& operator=(Setting&&) = delete;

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
            return SetValueImpl(std::move(value), true);
        }

        Setting& operator=(T value)
        {
            if (!Set(std::move(value)))
                throw std::invalid_argument{ "The setting rejected the assigned value." };

            return *this;
        }

        void Reset()
        {
            Set(m_DefaultValue);
        }

        bool IsModified() const
            requires Detail::EqualityComparable<T>
        {
            return !(m_Value == m_DefaultValue);
        }

        bool IsDirty() const
            requires Detail::EqualityComparable<T>
        {
            return !m_SavedValue || !(m_Value == *m_SavedValue);
        }

        void MarkSaved()
        {
            auto savedValue = std::make_unique<T>(m_Value);
            m_SavedValue.swap(savedValue);
        }

        void Apply() const
        {
            const T value = m_Value;
            const auto callbacks = m_ApplyCallbacks;

            for (const ApplyCallback& callback : callbacks)
                callback(value);
        }

        template <typename F>
        Setting& OnChanged(F&& callback) &
        {
            ChangeCallback candidate{ std::forward<F>(callback) };

            if (!candidate)
                throw std::invalid_argument{ "A change callback cannot be empty." };

            m_ChangedCallbacks.emplace_back(std::move(candidate));
            return *this;
        }

        template <typename F>
        Setting&& OnChanged(F&& callback) &&
        {
            static_cast<Setting&>(*this).OnChanged(std::forward<F>(callback));
            return std::move(*this);
        }

        template <typename Object, typename Method>
        Setting& OnChanged(Object* object, Method method) &
            requires std::is_invocable_v<Method, Object*, const T&, const T&>
        {
            if (!object)
                throw std::invalid_argument{ "A callback target cannot be null." };

            return OnChanged(
                [object, method](const T& previous, const T& current)
                {
                    std::invoke(method, object, previous, current);
                }
            );
        }

        template <typename Object, typename Method>
        Setting&& OnChanged(Object* object, Method method) &&
            requires std::is_invocable_v<Method, Object*, const T&, const T&>
        {
            if (!object)
                throw std::invalid_argument{ "A callback target cannot be null." };

            return std::move(*this).OnChanged(
                [object, method](const T& previous, const T& current)
                {
                    std::invoke(method, object, previous, current);
                }
            );
        }

        template <typename F>
        Setting& OnApply(F&& callback) &
        {
            ApplyCallback candidate{ std::forward<F>(callback) };

            if (!candidate)
                throw std::invalid_argument{ "An apply callback cannot be empty." };

            m_ApplyCallbacks.emplace_back(std::move(candidate));
            return *this;
        }

        template <typename F>
        Setting&& OnApply(F&& callback) &&
        {
            static_cast<Setting&>(*this).OnApply(std::forward<F>(callback));
            return std::move(*this);
        }

        template <typename Object, typename Method>
        Setting& OnApply(Object* object, Method method) &
            requires std::is_invocable_v<Method, Object*, const T&>
        {
            if (!object)
                throw std::invalid_argument{ "A callback target cannot be null." };

            return OnApply(
                [object, method](const T& value)
                {
                    std::invoke(method, object, value);
                }
            );
        }

        template <typename Object, typename Method>
        Setting&& OnApply(Object* object, Method method) &&
            requires std::is_invocable_v<Method, Object*, const T&>
        {
            if (!object)
                throw std::invalid_argument{ "A callback target cannot be null." };

            return std::move(*this).OnApply(
                [object, method](const T& value)
                {
                    std::invoke(method, object, value);
                }
            );
        }

        template <typename F>
        Setting& Validate(F&& validator) &
        {
            Validator candidate{ std::forward<F>(validator) };

            if (!candidate)
                throw std::invalid_argument{ "A setting validator cannot be empty." };

            if (!candidate(m_DefaultValue) || !candidate(m_Value))
                throw std::invalid_argument{ "The validator rejects the setting's default or current value." };

            m_Validator = std::move(candidate);
            return *this;
        }

        template <typename F>
        Setting&& Validate(F&& validator) &&
        {
            static_cast<Setting&>(*this).Validate(std::forward<F>(validator));
            return std::move(*this);
        }

        template <typename Object, typename Method>
        Setting& Validate(Object* object, Method method) &
            requires std::is_invocable_r_v<bool, Method, Object*, const T&>
        {
            if (!object)
                throw std::invalid_argument{ "A validator target cannot be null." };

            return Validate(
                [object, method](const T& value)
                {
                    return std::invoke(method, object, value);
                }
            );
        }

        template <typename Object, typename Method>
        Setting&& Validate(Object* object, Method method) &&
            requires std::is_invocable_r_v<bool, Method, Object*, const T&>
        {
            if (!object)
                throw std::invalid_argument{ "A validator target cannot be null." };

            return std::move(*this).Validate(
                [object, method](const T& value)
                {
                    return std::invoke(method, object, value);
                }
            );
        }

        Setting& Named(std::string name) &
        {
            SetSerializationName(std::move(name));
            return *this;
        }

        Setting&& Named(std::string name) &&
        {
            SetSerializationName(std::move(name));
            return std::move(*this);
        }

        void ClearValidator() noexcept
        {
            m_Validator = {};
        }

        void ClearOnChanged() noexcept
        {
            m_ChangedCallbacks.clear();
        }

        void ClearOnApply() noexcept
        {
            m_ApplyCallbacks.clear();
        }

        std::any GetValue() const override
        {
            return m_Value;
        }

        bool CanSetValue(const std::any& value) const override
        {
            const T* typedValue = std::any_cast<T>(&value);

            if (!typedValue)
                return false;

            return !m_Validator || m_Validator(*typedValue);
        }

        bool SetValue(const std::any& value) override
        {
            const T* typedValue = std::any_cast<T>(&value);
            return typedValue && Set(*typedValue);
        }

        bool SetValidatedValue(const std::any& value) override
        {
            const T* typedValue = std::any_cast<T>(&value);
            return typedValue && SetValueImpl(*typedValue, false);
        }

        const std::type_info& GetValueType() const noexcept override
        {
            return typeid(T);
        }

    private:
        bool SetValueImpl(T value, bool validate)
        {
            if (validate)
            {
                const auto validator = m_Validator;

                if (validator && !validator(value))
                    return false;
            }

            if constexpr (Detail::EqualityComparable<T>)
            {
                if (m_Value == value)
                    return true;
            }

            const auto callbacks = m_ChangedCallbacks;

            T previous = m_Value;
            T current = value;
            m_Value = value;

            for (const ChangeCallback& callback : callbacks)
                callback(previous, current);

            return true;
        }

        T m_DefaultValue;
        T m_Value;
        std::unique_ptr<T> m_SavedValue;
        Validator m_Validator;
        std::vector<ChangeCallback> m_ChangedCallbacks;
        std::vector<ApplyCallback> m_ApplyCallbacks;
    };

    class Settings : public Category
    {
    public:
        Settings()
            : Category(nullptr, {})
        {
        }

        virtual ~Settings() = default;

        Settings(const Settings&) = delete;
        Settings& operator=(const Settings&) = delete;
        Settings(Settings&&) = delete;
        Settings& operator=(Settings&&) = delete;
    };

    inline SettingBase* FindSetting(Category& category, std::string_view path)
    {
        const std::size_t separator = path.find('.');
        const std::string_view segment = path.substr(0, separator);

        for (Node* node : category.GetChildren())
        {
            if (node->GetName() != segment)
                continue;

            if (separator == std::string_view::npos)
                return node->GetKind() == NodeKind::Setting
                    ? static_cast<SettingBase*>(node)
                    : nullptr;

            if (node->GetKind() != NodeKind::Category)
                return nullptr;

            return FindSetting(
                static_cast<Category&>(*node),
                path.substr(separator + 1)
            );
        }

        return nullptr;
    }
}

#define PARAMOUNT_SETTING(Type, Name, DefaultValue) \
    ::Paramount::Setting<Type> Name = ::Paramount::Setting<Type>{this, #Name, DefaultValue}

#define PARAMOUNT_CATEGORY(Name, ...) \
    struct Name : ::Paramount::Category __VA_ARGS__ Name{{this, #Name}}
