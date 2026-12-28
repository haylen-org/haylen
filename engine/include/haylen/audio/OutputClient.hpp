// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `cb2f11bbc741818f638e0cc2b2807b8649ea8dcd893ec115ad42c92b62b3959f`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/PlaybackClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::audio {

// The client of the service `haylen.audio.Output`, which calls the table of its provider. The audio output that plays what the mixer of an app mixes, whose playback reads the mix on the realtime thread of the output. A runtime provides it where the audio library of the engine knows no output of the system, such as the page of a browser, whose playback is an audio worklet, or the output of a port, and a plugin provides it to play the mix anywhere else, such as the output of a professional sound card or a file. Without it the mixer plays through the device of the system that the audio library of the engine opens, and the mixer of a port with neither keeps time without sound, as a device that nobody hears would play.
class OutputClient final {
  public:
    // How an output trades its delay for its power.
    enum class Latency : std::uint32_t {
        Low,
        Balanced,
        PowerSaving,
    };

    // The output that the mixer asks for.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_OUTPUT_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Output.Request";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        OutputClient::Latency latency{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioOutputRequest toC(const Request& value) noexcept {
            HaylenAudioOutputRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.latency = static_cast<std::uint32_t>(value.latency);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenAudioOutputRequest& value) noexcept {
            Request result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.latency = static_cast<OutputClient::Latency>(value.latency);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Output";
    static constexpr std::string_view kAbsent = "The mixer plays through the device of the system that the audio library of the engine opens, or keeps time without sound where the platform has none.";

    OutputClient() = default;
    explicit OutputClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioOutputTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] PlaybackClient open(const OutputClient::Request& request, MixClient mix) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenAudioOutputRequest requestValue = OutputClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &requestValue, mix.getObject(), &result, failure.getError());
        failure.check(code, kName, "open");
        failure.requireWhole<PlaybackClient>(result, kName, "open");
        return PlaybackClient(result);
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
    const HaylenAudioOutputTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio

namespace haylen::core {

template <> struct EnumNames<haylen::audio::OutputClient::Latency> : EnumTable<haylen::audio::OutputClient::Latency> {
    static constexpr std::array<Entry, 3> kNames{{{"low", Value::Low}, {"balanced", Value::Balanced}, {"powerSaving", Value::PowerSaving}}};
};

} // namespace haylen::core
