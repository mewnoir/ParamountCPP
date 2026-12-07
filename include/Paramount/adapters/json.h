#pragma once

#include <Paramount/settings.h>

#include <nlohmann/json.hpp>

#include <any>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <typeindex>
#include <type_traits>
#include <utility>
#include <vector>

namespace Paramount::Adapters::Json
{
    using JsonValue = nlohmann::json;

    class CodecRegistry
    {
    public:
        using Encoder = std::function<JsonValue(const std::any&)>;
        using Decoder = std::function<std::any(const JsonValue&)>;

        CodecRegistry()
        {
            RegisterDefault<bool>();
            RegisterDefault<char>();
            RegisterDefault<signed char>();
            RegisterDefault<unsigned char>();
            RegisterDefault<short>();
            RegisterDefault<unsigned short>();
            RegisterDefault<int>();
            RegisterDefault<unsigned int>();
            RegisterDefault<long>();
            RegisterDefault<unsigned long>();
            RegisterDefault<long long>();
            RegisterDefault<unsigned long long>();
            RegisterDefault<std::int64_t>();
            RegisterDefault<std::uint64_t>();
            RegisterDefault<float>();
            RegisterDefault<double>();
            RegisterDefault<long double>();
            RegisterDefault<std::string>();
        }

        template <typename T>
        void Register(
            std::function<JsonValue(const T&)> encoder,
            std::function<T(const JsonValue&)> decoder
        )
        {
            static_assert(std::is_copy_constructible_v<T>, "Codec values must be copy constructible.");
            static_assert(std::is_copy_assignable_v<T>, "Codec values must be copy assignable.");

            if (!encoder || !decoder)
                throw std::invalid_argument{ "Codec functions cannot be empty." };

            Codec codec{
                [encoder = std::move(encoder)](const std::any& value)
                {
                    const T* typedValue = std::any_cast<T>(&value);

                    if (!typedValue)
                        throw std::invalid_argument{ "The value does not match the registered codec type." };

                    return encoder(*typedValue);
                },
                [decoder = std::move(decoder)](const JsonValue& value)
                {
                    return std::any{ std::in_place_type<T>, decoder(value) };
                }
            };

            m_Codecs.insert_or_assign(std::type_index{ typeid(T) }, std::move(codec));
        }

        template <typename T>
        void RegisterDefault()
        {
            Register<T>(
                [](const T& value)
                {
                    return JsonValue(value);
                },
                [](const JsonValue& value)
                {
                    return value.get<T>();
                }
            );
        }

        template <typename T>
        void RegisterEnum(std::initializer_list<std::pair<T, std::string_view>> values)
            requires std::is_enum_v<T>
        {
            if (values.size() == 0)
                throw std::invalid_argument{ "At least one enum value must be registered." };

            std::map<T, std::string> names;
            std::map<std::string, T, std::less<>> valuesByName;

            for (const auto& [value, name] : values)
            {
                if (name.empty())
                    throw std::invalid_argument{ "Enum names cannot be empty." };

                if (!names.emplace(value, name).second)
                    throw std::invalid_argument{ "An enum value was registered more than once." };

                if (!valuesByName.emplace(std::string{ name }, value).second)
                    throw std::invalid_argument{ "An enum name was registered more than once." };
            }

            Register<T>(
                [names = std::move(names)](const T& value)
                {
                    const auto iterator = names.find(value);

                    if (iterator == names.end())
                        throw std::invalid_argument{ "The enum value has no registered name." };

                    return JsonValue(iterator->second);
                },
                [valuesByName = std::move(valuesByName)](const JsonValue& value)
                {
                    if (!value.is_string())
                        throw std::invalid_argument{ "The enum JSON value must be a string." };

                    const auto iterator = valuesByName.find(value.get<std::string>());

                    if (iterator == valuesByName.end())
                        throw std::invalid_argument{ "The JSON value is not a registered enum name." };

                    return iterator->second;
                }
            );
        }

        bool Contains(std::type_index type) const
        {
            return m_Codecs.contains(type);
        }

        JsonValue Encode(std::type_index type, const std::any& value) const
        {
            const auto iterator = m_Codecs.find(type);

            if (iterator == m_Codecs.end())
                throw std::invalid_argument{ "No JSON converter is registered for this C++ type." };

            return iterator->second.Encode(value);
        }

        std::any Decode(std::type_index type, const JsonValue& value) const
        {
            const auto iterator = m_Codecs.find(type);

            if (iterator == m_Codecs.end())
                throw std::invalid_argument{ "No JSON converter is registered for this C++ type." };

            return iterator->second.Decode(value);
        }

    private:
        struct Codec
        {
            Encoder Encode;
            Decoder Decode;
        };

        std::map<std::type_index, Codec> m_Codecs;
    };

    enum class DeserializeStatus
    {
        Success,
        InvalidDocument,
        UnsupportedVersion,
        UnknownSetting,
        MissingConverter,
        InvalidValue,
        InvalidSettingsSchema
    };

    struct DeserializeOptions
    {
        bool IgnoreUnknownSettings = false;
    };

    struct DeserializeResult
    {
        DeserializeStatus Status = DeserializeStatus::Success;
        std::size_t RestoredCount = 0;
        std::string FailedPath;
        std::string Message;

        bool Succeeded() const noexcept
        {
            return Status == DeserializeStatus::Success;
        }
    };

    inline constexpr int CurrentFormatVersion = 1;

    namespace Detail
    {
        inline std::string FindDuplicateSerializationName(
            const Category& category,
            std::string_view parentPath = {}
        )
        {
            std::set<std::string> names;

            for (const Node* node : category.GetChildren())
            {
                const std::string& name = node->GetSerializationName();

                const std::string currentPath = parentPath.empty()
                    ? name
                    : std::string{ parentPath } + "." + name;

                if (!names.insert(name).second)
                    return currentPath;

                if (node->GetKind() == NodeKind::Category)
                {
                    const std::string duplicatePath = FindDuplicateSerializationName(
                        static_cast<const Category&>(*node),
                        currentPath
                    );

                    if (!duplicatePath.empty())
                        return duplicatePath;
                }
            }

            return {};
        }

        inline void SerializeCategory(
            const Category& category,
            JsonValue& output,
            const CodecRegistry& codecs
        )
        {
            for (const Node* node : category.GetChildren())
            {
                const std::string& name = node->GetSerializationName();

                if (output.contains(name))
                    throw std::invalid_argument{ "Duplicate serialization names exist in the settings category." };

                if (node->GetKind() == NodeKind::Category)
                {
                    JsonValue child = JsonValue::object();
                    SerializeCategory(static_cast<const Category&>(*node), child, codecs);
                    output[name] = std::move(child);
                    continue;
                }

                const auto& setting = static_cast<const SettingBase&>(*node);
                output[name] = codecs.Encode(
                    std::type_index{ setting.GetValueType() },
                    setting.GetValue()
                );
            }
        }

        struct PendingValue
        {
            SettingBase* Setting = nullptr;
            std::any Value;
            std::string Path;
        };

        inline DeserializeResult DecodeCategory(
            Category& category,
            const JsonValue& input,
            const CodecRegistry& codecs,
            const DeserializeOptions& options,
            std::string path,
            std::vector<PendingValue>& pending
        )
        {
            if (!input.is_object())
            {
                return {
                    DeserializeStatus::InvalidValue,
                    0,
                    std::move(path),
                    "A settings category must be represented by a JSON object."
                };
            }

            for (auto iterator = input.begin(); iterator != input.end(); ++iterator)
            {
                Node* match = nullptr;

                for (Node* node : category.GetChildren())
                {
                    if (node->GetSerializationName() == iterator.key())
                    {
                        match = node;
                        break;
                    }
                }

                const std::string currentPath = path.empty()
                    ? iterator.key()
                    : path + "." + iterator.key();

                if (!match)
                {
                    if (options.IgnoreUnknownSettings)
                        continue;

                    return {
                        DeserializeStatus::UnknownSetting,
                        0,
                        currentPath,
                        "The JSON document contains an unknown setting or category."
                    };
                }

                if (match->GetKind() == NodeKind::Category)
                {
                    DeserializeResult result = DecodeCategory(
                        static_cast<Category&>(*match),
                        iterator.value(),
                        codecs,
                        options,
                        currentPath,
                        pending
                    );

                    if (!result.Succeeded())
                        return result;

                    continue;
                }

                auto& setting = static_cast<SettingBase&>(*match);
                const std::type_index type{ setting.GetValueType() };

                if (!codecs.Contains(type))
                {
                    return {
                        DeserializeStatus::MissingConverter,
                        0,
                        currentPath,
                        "No JSON converter is registered for the setting type."
                    };
                }

                try
                {
                    pending.push_back(
                        PendingValue{
                            &setting,
                            codecs.Decode(type, iterator.value()),
                            currentPath
                        }
                    );
                }
                catch (const std::exception& exception)
                {
                    return {
                        DeserializeStatus::InvalidValue,
                        0,
                        currentPath,
                        exception.what()
                    };
                }
            }

            return {};
        }
    }

    inline JsonValue Serialize(const Settings& settings, const CodecRegistry& codecs)
    {
        const std::string duplicatePath = Detail::FindDuplicateSerializationName(settings);

        if (!duplicatePath.empty())
        {
            throw std::invalid_argument{
                "Duplicate serialization name at path: " + duplicatePath
            };
        }

        JsonValue document = JsonValue::object();
        JsonValue values = JsonValue::object();

        Detail::SerializeCategory(settings, values, codecs);

        document["version"] = CurrentFormatVersion;
        document["settings"] = std::move(values);
        return document;
    }

    inline DeserializeResult Deserialize(
        Settings& settings,
        const JsonValue& document,
        const CodecRegistry& codecs,
        DeserializeOptions options = {}
    )
    {
        if (!document.is_object()
            || !document.contains("version")
            || !document.contains("settings")
            || !document["version"].is_number_integer()
            || !document["settings"].is_object())
        {
            return {
                DeserializeStatus::InvalidDocument,
                0,
                {},
                "The JSON document must contain an integer version and an object named settings."
            };
        }

        if (document["version"] != CurrentFormatVersion)
        {
            return {
                DeserializeStatus::UnsupportedVersion,
                0,
                {},
                "The JSON document version is not supported."
            };
        }

        const std::string duplicatePath = Detail::FindDuplicateSerializationName(settings);

        if (!duplicatePath.empty())
        {
            return {
                DeserializeStatus::InvalidSettingsSchema,
                0,
                duplicatePath,
                "The settings schema contains duplicate serialization names."
            };
        }

        std::vector<Detail::PendingValue> pending;
        const DeserializeResult decodeResult = Detail::DecodeCategory(
            settings,
            document["settings"],
            codecs,
            options,
            {},
            pending
        );

        if (!decodeResult.Succeeded())
            return decodeResult;

        for (const Detail::PendingValue& entry : pending)
        {
            try
            {
                if (!entry.Setting->CanSetValue(entry.Value))
                {
                    return {
                        DeserializeStatus::InvalidValue,
                        0,
                        entry.Path,
                        "The setting rejected the decoded value."
                    };
                }
            }
            catch (const std::exception& exception)
            {
                return {
                    DeserializeStatus::InvalidValue,
                    0,
                    entry.Path,
                    exception.what()
                };
            }
        }

        DeserializeResult result;

        for (const Detail::PendingValue& entry : pending)
        {
            if (!entry.Setting->SetValidatedValue(entry.Value))
            {
                return {
                    DeserializeStatus::InvalidValue,
                    result.RestoredCount,
                    entry.Path,
                    "The setting rejected the decoded value."
                };
            }

            ++result.RestoredCount;
        }

        return result;
    }
}
