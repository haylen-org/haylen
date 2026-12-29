// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `3399121159653e44e4531a844f86b7fc7fc216e23b4a75bb243793611d76ed6d`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypeAccessorsProvider.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/platform/AudioSessionClient.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Session`, which calls the table of its provider. The audio session of the app, which combines the requests of its owners into the one session of the system that `haylen.platform.AudioSession` applies: the session of `haylen.json` while a voice that holds the session plays and the requests of scripts and plugins, such as a plugin whose player of the platform plays a video or a call. Recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield of the requests, so a plugin whose player holds the audio focus of the system lowers or pauses the mixer of the app instead of the mixer taking the focus back. While an interruption holds the sound, the request of the app stays as it was when it began.
class SessionClient final {
  public:
    // What the mixer of the app does while a request lasts.
    enum class Yield : std::uint32_t {
        None,
        Duck,
        Pause,
    };

    // What an owner needs of the audio session while its request lasts.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SESSION_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Session.Request";

        haylen::platform::AudioSessionClient::Category category{};
        bool mixWithOthers{};
        bool record{};
        bool voice{};
        SessionClient::Yield yield{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSessionRequest toC(const Request& value) noexcept {
            HaylenAudioSessionRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.category = static_cast<std::uint32_t>(value.category);
            result.mixWithOthers = value.mixWithOthers;
            result.record = value.record;
            result.voice = value.voice;
            result.yield = static_cast<std::uint32_t>(value.yield);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenAudioSessionRequest& value) noexcept {
            Request result;
            result.category = static_cast<haylen::platform::AudioSessionClient::Category>(value.category);
            result.mixWithOthers = value.mixWithOthers;
            result.record = value.record;
            result.voice = value.voice;
            result.yield = static_cast<SessionClient::Yield>(value.yield);
            result.next = value.header.next;
            return result;
        }
    };

    // The session that the requests combine into changed, in the frame that it changed, after the session of the system took it.
    struct AudioSessionChanged {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SESSION_AUDIO_SESSION_CHANGED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Session.AudioSessionChanged";

        bool active{};
        std::string_view category{};
        bool record{};
        bool voice{};
        bool mixWithOthers{};
        std::string_view yield{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSessionAudioSessionChanged toC(const AudioSessionChanged& value) noexcept {
            HaylenAudioSessionAudioSessionChanged result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.active = value.active;
            result.category = haylen::core::ContractValues::toC(value.category);
            result.record = value.record;
            result.voice = value.voice;
            result.mixWithOthers = value.mixWithOthers;
            result.yield = haylen::core::ContractValues::toC(value.yield);
            return result;
        }
        [[nodiscard]] static AudioSessionChanged fromC(const HaylenAudioSessionAudioSessionChanged& value) noexcept {
            AudioSessionChanged result;
            result.active = value.active;
            result.category = haylen::core::ContractValues::fromC(value.category);
            result.record = value.record;
            result.voice = value.voice;
            result.mixWithOthers = value.mixWithOthers;
            result.yield = haylen::core::ContractValues::fromC(value.yield);
            result.next = value.header.next;
            return result;
        }

        // The name of the type of the event in the type registry, by which plugins hear it and scripts hear it with a lowercase first letter.
        static constexpr std::string_view kName = "AudioSessionChanged";

        // Reads the fields of the event for the type registry by their places, so the inspector, the listeners of every plugin and the scripts read it, while nothing writes it.
        class Accessors final : public haylen::core::TypeAccessorsProvider {
          public:
            [[nodiscard]] const haylen::core::Variant& read(HaylenInstance target, std::uint32_t property) override {
                const auto& event = *static_cast<const HaylenAudioSessionAudioSessionChanged*>(target.pointer);
                switch (property) {
                case 0:
                    value = haylen::core::Variant::fromBool(event.active);
                    break;
                case 1:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.category)));
                    break;
                case 2:
                    value = haylen::core::Variant::fromBool(event.record);
                    break;
                case 3:
                    value = haylen::core::Variant::fromBool(event.voice);
                    break;
                case 4:
                    value = haylen::core::Variant::fromBool(event.mixWithOthers);
                    break;
                case 5:
                    value = haylen::core::Variant::fromString(std::string(haylen::core::ContractValues::fromC(event.yield)));
                    break;
                default:
                    throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"AudioSessionChanged\" has no property at that place.");
                }
                return value;
            }
            void write(HaylenInstance, std::uint32_t, const haylen::core::Variant&) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The fields of the event \"AudioSessionChanged\" are read-only.");
            }
            [[nodiscard]] const haylen::core::Variant& invoke(HaylenInstance, std::uint32_t, std::span<const HaylenVariant>) override {
                throw haylen::core::ContractError(HAYLEN_RESULT_INVALID, "The event \"AudioSessionChanged\" has no methods.");
            }
            [[nodiscard]] bool isValid(HaylenInstance) noexcept override {
                return true;
            }

          private:
            haylen::core::Variant value;
        };

        // Registers the type of the event through `haylen.core.Types`, which its publisher does once in its start before it emits the event, and returns the id of the type, which `emit` and the listeners take.
        [[nodiscard]] static std::uint32_t addType(const haylen::core::TypesClient& types) {
            static const std::array<HaylenCoreTypesProperty, 6> properties{{
                haylen::core::TypesClient::Property::toC({.name = "active", .kind = haylen::core::TypesClient::Kind::Boolean, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "category", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "record", .kind = haylen::core::TypesClient::Kind::Boolean, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "voice", .kind = haylen::core::TypesClient::Kind::Boolean, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "mixWithOthers", .kind = haylen::core::TypesClient::Kind::Boolean, .access = haylen::core::TypesClient::Access::ReadOnly}),
                haylen::core::TypesClient::Property::toC({.name = "yield", .kind = haylen::core::TypesClient::Kind::String, .access = haylen::core::TypesClient::Access::ReadOnly}),
            }};
            static Accessors& accessors = *new Accessors();
            return types.add({.name = kName, .category = haylen::core::TypesClient::Category::Event, .properties = properties, .methods = {}}, accessors.getClient());
        }

        // Publishes the event through `haylen.core.Events` as the type that `addType` returned, on a channel or on none for an empty text, and tells whether a listener consumed it.
        [[nodiscard]] static bool emit(const haylen::core::EventsClient& events, std::uint32_t type, const AudioSessionChanged& published, std::string_view channel) {
            HaylenAudioSessionAudioSessionChanged form = toC(published);
            return events.emit({.type = type, .pointer = &form}, channel);
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Session";

    SessionClient() = default;
    explicit SessionClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioSessionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle addRequest(const SessionClient::Request& request, HaylenOwner owner) const {
        const HaylenAudioSessionRequest requestValue = SessionClient::Request::toC(request);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addRequest(self, &requestValue, owner, &result, failure.getError());
        failure.check(code, kName, "addRequest");
        return result;
    }

    void removeRequest(HaylenHandle request) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeRequest(self, request, failure.getError());
        failure.check(code, kName, "removeRequest");
    }

    [[nodiscard]] haylen::platform::AudioSessionClient::State getState() const noexcept {
        HaylenPlatformAudioSessionState result{};
        table->getState(self, &result);
        return haylen::platform::AudioSessionClient::State::fromC(result);
    }

    [[nodiscard]] SessionClient::Yield getYield() const noexcept {
        return static_cast<SessionClient::Yield>(table->getYield(self));
    }

    void endInterruption(HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->endInterruption(self, answer, failure.getError());
        failure.check(code, kName, "endInterruption");
    }

  private:
    const HaylenAudioSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::SessionClient::Yield> : EnumTable<haylen::audio::SessionClient::Yield> {
    static constexpr std::array<Entry, 3> kNames{{{"none", Value::None}, {"duck", Value::Duck}, {"pause", Value::Pause}}};
};

} // namespace haylen::core
