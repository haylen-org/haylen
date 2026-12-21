// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `51ed76c600633660d2fcf884290f667fcdd1e3f74b196498680cd3769a438cc8`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioPlaybackClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.AudioOutput`, which calls the table of its provider. The audio output of a platform, which plays what the mixer of each app mixes. A runtime provides it where the audio library of the engine knows no output of the system, such as the page of a browser or the output of a port, and the mixer of a port without it keeps time without sound, as a device that nobody hears would play.
class AudioOutputClient final {
  public:
    // How an output trades its delay for its power.
    enum class Latency : std::uint32_t {
        Low,
        Balanced,
        PowerSaving,
    };

    // The output that the mixer asks for.
    struct Request {
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        AudioOutputClient::Latency latency{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAudioOutputRequest toC(const Request& value) noexcept {
            HaylenPlatformAudioOutputRequest result{};
            result.header.type = HAYLEN_PLATFORM_AUDIO_OUTPUT_REQUEST_TYPE;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.latency = static_cast<std::uint32_t>(value.latency);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenPlatformAudioOutputRequest& value) noexcept {
            Request result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.latency = static_cast<AudioOutputClient::Latency>(value.latency);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.AudioOutput";
    static constexpr std::string_view kAbsent = "This platform has no audio output for the engine to play through.";

    AudioOutputClient() = default;
    explicit AudioOutputClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAudioOutputTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] AudioPlaybackClient open(const AudioOutputClient::Request& request, AudioMixClient mix) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformAudioOutputRequest requestValue = AudioOutputClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &requestValue, mix.getObject(), &result, failure.getError());
        failure.check(code, kName, "open");
        return AudioPlaybackClient(result);
    }

    [[nodiscard]] std::uint32_t getRouteChannels() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getRouteChannels(self);
    }

    [[nodiscard]] std::uint32_t getRouteChanges() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getRouteChanges(self);
    }

  private:
    const HaylenPlatformAudioOutputTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AudioOutputClient::Latency> : EnumTable<haylen::platform::AudioOutputClient::Latency> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"balanced", Value::Balanced}, {"powerSaving", Value::PowerSaving}}};
};

} // namespace haylen::core
