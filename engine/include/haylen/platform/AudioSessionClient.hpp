// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `fb5a7f7efc129fada156dbd9756b054682ca2339b93b3e5d8970da09e3601933`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.AudioSession`, which calls the table of its provider. The audio session of the system, on a platform where the system decides how the sound of an app shares the speakers with the sound of other apps, such as the audio session of iOS, iPadOS, tvOS, visionOS and Mac Catalyst, the audio focus of Android and the audio session of a web page in a browser that has one. The audio plugin combines the requests of the owners of the app into one state, which it applies when it starts, whenever the state changes and once an interruption ends, so the system session follows the requests and the audio library of the engine never sets it.
class AudioSessionClient final {
  public:
    // How the sound of the app shares the speakers with the sound of other apps.
    enum class Category : std::uint32_t {
        Ambient,
        SoloAmbient,
        Playback,
    };

    // The session that the requests of the app combine into.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_AUDIO_SESSION_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.AudioSession.State";

        bool active{};
        AudioSessionClient::Category category{};
        bool record{};
        bool voice{};
        bool mixWithOthers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAudioSessionState toC(const State& value) noexcept {
            HaylenPlatformAudioSessionState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.active = value.active;
            result.category = static_cast<std::uint32_t>(value.category);
            result.record = value.record;
            result.voice = value.voice;
            result.mixWithOthers = value.mixWithOthers;
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenPlatformAudioSessionState& value) noexcept {
            State result;
            result.active = value.active;
            result.category = static_cast<AudioSessionClient::Category>(value.category);
            result.record = value.record;
            result.voice = value.voice;
            result.mixWithOthers = value.mixWithOthers;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.AudioSession";
    static constexpr std::string_view kAbsent = "This platform plays the sound of every app along with the others, so the requests of the session change nothing of the system.";

    AudioSessionClient() = default;
    explicit AudioSessionClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAudioSessionTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void apply(const AudioSessionClient::State& state) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformAudioSessionState stateValue = AudioSessionClient::State::toC(state);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, &stateValue, failure.getError());
        failure.check(code, kName, "apply");
    }

    void endInterruption(HaylenCallback answer) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->endInterruption(self, answer, failure.getError());
        failure.check(code, kName, "endInterruption");
    }

  private:
    const HaylenPlatformAudioSessionTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AudioSessionClient::Category> : EnumTable<haylen::platform::AudioSessionClient::Category> {
    static constexpr std::array<Entry, 3> kNames{{{"ambient", Value::Ambient}, {"soloAmbient", Value::SoloAmbient}, {"playback", Value::Playback}}};
};

} // namespace haylen::core
