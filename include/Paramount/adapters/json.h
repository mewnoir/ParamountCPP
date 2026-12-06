#pragma once

#include <Paramount/registry.h>

#include <nlohmann/json.hpp>

#include <any>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <typeindex>
#include <type_traits>
#include <utility>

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
            RegisterDefault<int>();
            RegisterDefault<unsigned int>();
            RegisterDefault<std::int64_t>();
            RegisterDefault<std::uint64_t>();
            RegisterDefault<float>();
            RegisterDefault<double>();
            RegisterDefault<std::string>();
        }

        template <typename T>
        void Register(
            std::function<JsonValue(const T&)> encoder,
            std::function<T(const JsonValue&)> decoder
        )
        {
            static_assert(
                std::is_copy_constructible_v<T>,
                "JSON codec values must be copy constructible."
            );
            static_assert(
                std::is_copy_assignable_v<T>,
                "JSON codec values must be copy assignable."
            );

            if (!encoder || !decoder)
                throw std::invalid_argument{ "JSON codec functions cannot be empty." };

            Codec codec{
                [encoder = std::move(encoder)](const std::any& value)
                {
                    const T* typedValue = std::any_cast<T>(&value);
                    if (!typedValue)
                        throw std::invalid_argument{ "The value does not match the JSON codec type." };

                    return encoder(*typedValue);
                },
                [decoder = std::move(decoder)](const JsonValue& value)
                {
                    T decodedValue = decoder(value);
                    return std::any{ std::in_place_type<T>, decodedValue };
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
                    return JsonValue{ value };
                },
                [](const JsonValue& value)
                {
                    return value.get<T>();
                }
            );
        }

        template <typename T>
        bool Remove() noexcept
        {
            return m_Codecs.erase(std::type_index{ typeid(T) }) != 0;
        }

        bool Contains(std::type_index type) const
        {
            return m_Codecs.contains(type);
        }

        JsonValue Encode(std::type_index type, const std::any& value) const
        {
            const auto iterator = m_Codecs.find(type);
            if (iterator == m_Codecs.end())
                throw std::invalid_argument{ "No JSON codec is registered for the setting value type." };

            return iterator->second.Encode(value);
        }

        std::any Decode(std::type_index type, const JsonValue& value) const
        {
            const auto iterator = m_Codecs.find(type);
            if (iterator == m_Codecs.end())
                throw std::invalid_argument{ "No JSON codec is registered for the setting value type." };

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
        MissingCodec,
        InvalidValue,
        RegistrationChanged
    };

    struct DeserializeOptions
    {
        bool IgnoreUnknownSettings = false;
    };

    struct DeserializeResult
    {
        DeserializeStatus Status = DeserializeStatus::Success;
        std::size_t RestoredCount = 0;
        std::string FailedIdentifier;
        std::string Message;

        bool Succeeded() const noexcept
        {
            return Status == DeserializeStatus::Success;
        }
    };

    inline constexpr int CurrentFormatVersion = 1;

    inline JsonValue Serialize(
        const Registry& registry,
        const CodecRegistry& codecs
    )
    {
        JsonValue document = JsonValue::object();
        JsonValue settings = JsonValue::object();
        const RegistrySnapshot snapshot = registry.GetSnapshot();

        for (const SettingSnapshotEntry& entry : snapshot.Entries)
        {
            settings[entry.Identifier] = codecs.Encode(
                std::type_index{ entry.Value.type() },
                entry.Value
            );
        }

        document["version"] = CurrentFormatVersion;
        document["settings"] = std::move(settings);
        return document;
    }

    inline DeserializeResult Deserialize(
        Registry& registry,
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
            return DeserializeResult{
                DeserializeStatus::InvalidDocument,
                0,
                {},
                "The JSON configuration must contain an integer version and an object named settings."
            };
        }

        if (document["version"] != CurrentFormatVersion)
        {
            return DeserializeResult{
                DeserializeStatus::UnsupportedVersion,
                0,
                {},
                "The JSON configuration version is not supported."
            };
        }

        const RegistrySnapshot currentSnapshot = registry.GetSnapshot();
        std::map<std::string, const SettingSnapshotEntry*, std::less<>> currentSettings;

        for (const SettingSnapshotEntry& entry : currentSnapshot.Entries)
            currentSettings.emplace(entry.Identifier, &entry);

        RegistrySnapshot restoreSnapshot;
        restoreSnapshot.Entries.reserve(document["settings"].size());

        for (auto iterator = document["settings"].begin();
             iterator != document["settings"].end();
             ++iterator)
        {
            const auto current = currentSettings.find(iterator.key());

            if (current == currentSettings.end())
            {
                if (options.IgnoreUnknownSettings)
                    continue;

                return DeserializeResult{
                    DeserializeStatus::UnknownSetting,
                    0,
                    iterator.key(),
                    "The JSON configuration contains an identifier that is not registered."
                };
            }

            const std::type_index valueType{ current->second->Value.type() };

            if (!codecs.Contains(valueType))
            {
                return DeserializeResult{
                    DeserializeStatus::MissingCodec,
                    0,
                    iterator.key(),
                    "No JSON codec is registered for the setting value type."
                };
            }

            std::any decodedValue;

            try
            {
                decodedValue = codecs.Decode(valueType, iterator.value());
            }
            catch (const std::exception& exception)
            {
                return DeserializeResult{
                    DeserializeStatus::InvalidValue,
                    0,
                    iterator.key(),
                    exception.what()
                };
            }

            restoreSnapshot.Entries.push_back(
                SettingSnapshotEntry{
                    iterator.key(),
                    std::move(decodedValue)
                }
            );
        }

        const SnapshotRestoreResult restoreResult = registry.RestoreSnapshot(restoreSnapshot);

        if (!restoreResult.Succeeded())
        {
            const bool registrationChanged =
                restoreResult.Status == SnapshotRestoreStatus::MissingSetting
                || restoreResult.Status == SnapshotRestoreStatus::TypeMismatch
                || restoreResult.Status == SnapshotRestoreStatus::RegistrationChanged;

            return DeserializeResult{
                registrationChanged
                    ? DeserializeStatus::RegistrationChanged
                    : DeserializeStatus::InvalidDocument,
                restoreResult.RestoredCount,
                restoreResult.FailedIdentifier,
                "The registry rejected the decoded JSON snapshot."
            };
        }

        return DeserializeResult{
            DeserializeStatus::Success,
            restoreResult.RestoredCount,
            {},
            {}
        };
    }
}
