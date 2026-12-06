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
    /**
     * @brief JSON value type used by the ParamountCPP adapter.
     *
     * This alias exposes the nlohmann::json type used by codec callbacks and
     * serialization functions.
     */
    using JsonValue = nlohmann::json;

    /**
     * @brief Maps C++ setting value types to JSON encoders and decoders.
     *
     * A CodecRegistry starts with codecs for bool, int, unsigned int,
     * std::int64_t, std::uint64_t, float, double, and std::string. Applications
     * can register custom codecs for additional copyable value types.
     *
     * Registering a codec for an existing type replaces that type's previous
     * codec. Codec registries are independent and are not shared globally.
     */
    class CodecRegistry
    {
    public:
        /** @brief Type-erased function that encodes a value as JSON. */
        using Encoder = std::function<JsonValue(const std::any&)>;

        /** @brief Type-erased function that decodes a JSON value into std::any. */
        using Decoder = std::function<std::any(const JsonValue&)>;

        /**
         * @brief Creates a codec registry populated with the built-in scalar codecs.
         */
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

        /**
         * @brief Registers or replaces a codec for a value type.
         *
         * The encoder converts a typed value to JSON. The decoder converts a
         * JSON value back to the exact C++ type. Both functions must be
         * non-empty, and T must be copy constructible and copy assignable.
         *
         * @tparam T C++ value type handled by this codec.
         * @param encoder Function that converts const T& to JsonValue.
         * @param decoder Function that converts JsonValue to T.
         * @throws std::invalid_argument If either function is empty.
         *
         * Exceptions thrown by the encoder or decoder are propagated by
         * Encode or Decode.
         */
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

        /**
         * @brief Registers the default nlohmann::json conversion for T.
         *
         * This uses JsonValue(value) for encoding and value.get<T>() for
         * decoding. Use Register when a type needs a custom JSON representation.
         *
         * @tparam T Copyable value type supported by nlohmann::json conversions.
         */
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

        /**
         * @brief Removes the codec registered for T.
         * @tparam T C++ value type.
         * @return true if a codec was removed; false if none was registered.
         */
        template <typename T>
        bool Remove() noexcept
        {
            return m_Codecs.erase(std::type_index{ typeid(T) }) != 0;
        }

        /**
         * @brief Checks whether a codec exists for an exact C++ type.
         * @param type Runtime type identifier.
         */
        bool Contains(std::type_index type) const
        {
            return m_Codecs.contains(type);
        }

        /**
         * @brief Encodes a type-erased value using its registered codec.
         *
         * @param type Exact C++ type of the value.
         * @param value Type-erased value to encode.
         * @return Encoded JSON value.
         * @throws std::invalid_argument If no codec exists or the std::any
         * value does not contain the requested type.
         * Exceptions thrown by the encoder propagate.
         */
        JsonValue Encode(std::type_index type, const std::any& value) const
        {
            const auto iterator = m_Codecs.find(type);
            if (iterator == m_Codecs.end())
                throw std::invalid_argument{ "No JSON codec is registered for the setting value type." };

            return iterator->second.Encode(value);
        }

        /**
         * @brief Decodes a JSON value using the codec for an exact C++ type.
         *
         * @param type Expected C++ value type.
         * @param value JSON value to decode.
         * @return Decoded value stored in std::any.
         * @throws std::invalid_argument If no codec exists.
         * Exceptions thrown by the decoder propagate.
         */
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

    /**
     * @brief Describes the outcome of deserializing a JSON configuration.
     */
    enum class DeserializeStatus
    {
        /** @brief The document was decoded and the matching settings were restored. */
        Success,

        /** @brief The document does not have the required top-level structure. */
        InvalidDocument,

        /** @brief The document uses a format version not supported by this adapter. */
        UnsupportedVersion,

        /** @brief The document contains a setting identifier not registered in the target Registry. */
        UnknownSetting,

        /** @brief No codec is registered for one of the target setting types. */
        MissingCodec,

        /** @brief A codec could not decode a JSON value. */
        InvalidValue,

        /** @brief The target Registry changed while the decoded snapshot was being restored. */
        RegistrationChanged
    };

    /**
     * @brief Controls how deserialization handles unknown setting identifiers.
     */
    struct DeserializeOptions
    {
        /**
         * @brief Skip document entries that do not match a registered setting.
         *
         * When false, an unknown identifier stops deserialization with
         * DeserializeStatus::UnknownSetting. Missing settings are never created.
         */
        bool IgnoreUnknownSettings = false;
    };

    /**
     * @brief Result returned by Deserialize.
     *
     * RestoredCount reports how many entries the Registry reports as restored.
     * FailedIdentifier is empty on success. Message provides additional
     * information for failures detected by the adapter.
     */
    struct DeserializeResult
    {
        /** @brief Overall deserialization status. */
        DeserializeStatus Status = DeserializeStatus::Success;

        /** @brief Number of entries restored before completion or failure. */
        std::size_t RestoredCount = 0;

        /** @brief Identifier associated with the failure, or empty on success. */
        std::string FailedIdentifier;

        /** @brief Human-readable failure description, or empty on success. */
        std::string Message;

        /**
         * @brief Checks whether deserialization completed successfully.
         */
        bool Succeeded() const noexcept
        {
            return Status == DeserializeStatus::Success;
        }
    };

    /** @brief Current version of the JSON configuration document format. */
    inline constexpr int CurrentFormatVersion = 1;

    /**
     * @brief Serializes the current values of a Registry into a JSON document.
     *
     * The returned document has a version field and a settings object keyed by
     * setting identifier. Only currently registered settings are included.
     * This function does not perform file I/O, apply settings, or mark values
     * as saved.
     *
     * @param registry Registry whose current values are captured.
     * @param codecs Codecs used to convert each setting value.
     * @return JSON object containing the format version and setting values.
     * @throws std::invalid_argument If a setting value has no registered codec.
     * Exceptions thrown by a codec propagate.
     */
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

    /**
     * @brief Decodes a JSON configuration and restores matching Registry settings.
     *
     * The document must be an object containing an integer version and an
     * object named settings. Its version must equal CurrentFormatVersion.
     * Every known value is decoded before Registry mutation begins. Unknown
     * identifiers are rejected by default and can optionally be skipped.
     *
     * The operation does not create settings, perform file I/O, invoke
     * Registry::ApplyAll, or mark restored values as saved. Once restoration
     * begins, Registry validation and callback exceptions propagate; as with
     * Registry::RestoreSnapshot, such exceptions may leave earlier entries
     * restored.
     *
     * @param registry Registry receiving the decoded values.
     * @param document JSON configuration document.
     * @param codecs Codecs used to decode each setting value.
     * @param options Controls handling of unknown setting identifiers.
     * @return Status, restored count, failed identifier, and diagnostic message.
     */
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
