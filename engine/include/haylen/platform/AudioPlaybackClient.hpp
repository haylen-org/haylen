// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `27f0e1867a9cf2c63dc37b4bd8bbafa1db55b5af0383347518bc373b60a68f82`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.AudioPlayback`, which calls the table of its provider. One opening of the audio output, which the mixer starts and stops and releases when it closes the output. The start and the stop never fail, and a playback that stops working after it opened says why through `getFailure`, which the frame thread asks once per frame.
class AudioPlaybackClient final {
  public:
    // What a playback plays, which the engine converts the mix to when it differs from the request, and the periods it keeps ahead of the speakers, which give the latency that apps read.
    struct Format {
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        std::uint32_t periodFrames{};
        std::uint32_t periods{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAudioPlaybackFormat toC(const Format& value) noexcept {
            HaylenPlatformAudioPlaybackFormat result{};
            result.header.type = HAYLEN_PLATFORM_AUDIO_PLAYBACK_FORMAT_TYPE;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.periodFrames = value.periodFrames;
            result.periods = value.periods;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenPlatformAudioPlaybackFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.periodFrames = value.periodFrames;
            result.periods = value.periods;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.AudioPlayback";

    AudioPlaybackClient() = default;
    explicit AudioPlaybackClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAudioPlaybackTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] AudioPlaybackClient::Format getFormat() const noexcept {
        HaylenPlatformAudioPlaybackFormat result{};
        table->getFormat(self, &result);
        return AudioPlaybackClient::Format::fromC(result);
    }

    void start() const noexcept {
        table->start(self);
    }

    void stop() const noexcept {
        table->stop(self);
    }

    [[nodiscard]] bool isLocked() const noexcept {
        return table->isLocked(self);
    }

    [[nodiscard]] std::string_view getFailure() const noexcept {
        return haylen::core::ContractValues::fromC(table->getFailure(self));
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformAudioPlaybackTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
