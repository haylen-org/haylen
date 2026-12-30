// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `705dafcdbb0841d314dfd6798922782c8799552cfd273e755f0301a34cd66b0b`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Playback`, which calls the table of its provider. One opening of the audio output, which the mixer starts and stops and releases when it closes the output. The start and the stop never fail, and a playback that stops working after it opened says why through `getFailure`, which the frame thread asks once per frame.
class PlaybackClient final {
  public:
    // What a playback plays, which the engine converts the mix to when it differs from the request, and the periods it keeps ahead of the speakers, which give the latency that apps read.
    struct Format {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_PLAYBACK_FORMAT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Playback.Format";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        std::uint32_t periodFrames{};
        std::uint32_t periods{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioPlaybackFormat toC(const Format& value) noexcept {
            HaylenAudioPlaybackFormat result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.periodFrames = value.periodFrames;
            result.periods = value.periods;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioPlaybackFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.periodFrames = value.periodFrames;
            result.periods = value.periods;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Playback";

    PlaybackClient() = default;
    explicit PlaybackClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioPlaybackTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getFormat == nullptr) {
            return "the function \"getFormat\"";
        }
        if (table->start == nullptr) {
            return "the function \"start\"";
        }
        if (table->stop == nullptr) {
            return "the function \"stop\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] PlaybackClient::Format getFormat() const noexcept {
        HaylenAudioPlaybackFormat result{};
        table->getFormat(self, &result);
        return PlaybackClient::Format::fromC(result);
    }

    void start() const noexcept {
        table->start(self);
    }

    void stop() const noexcept {
        table->stop(self);
    }

    [[nodiscard]] bool isLocked() const noexcept {
        if (table->isLocked == nullptr) {
            return false;
        }
        return table->isLocked(self);
    }

    [[nodiscard]] std::string_view getFailure() const noexcept {
        if (table->getFailure == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getFailure(self));
    }

    [[nodiscard]] bool isInterrupted() const noexcept {
        if (table->isInterrupted == nullptr) {
            return false;
        }
        return table->isInterrupted(self);
    }

    [[nodiscard]] bool canRest() const noexcept {
        if (table->canRest == nullptr) {
            return false;
        }
        return table->canRest(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenAudioPlaybackTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
