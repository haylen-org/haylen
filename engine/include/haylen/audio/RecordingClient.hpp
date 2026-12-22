// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `182b8435f4ed17c6ff056d30985ec40b7cc97fca36ec527841401ed919cdabc8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Recording`, which calls the table of its provider. One opening of the audio input, which the engine starts once it read its format and stops and releases when the app closes the input. The start and the stop never fail, and a recording that stops working after it opened says why through `getFailure`.
class RecordingClient final {
  public:
    // What a recording writes into its sink.
    struct Format {
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioRecordingFormat toC(const Format& value) noexcept {
            HaylenAudioRecordingFormat result{};
            result.header.type = HAYLEN_AUDIO_RECORDING_FORMAT_TYPE;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioRecordingFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Recording";

    RecordingClient() = default;
    explicit RecordingClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioRecordingTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] RecordingClient::Format getFormat() const noexcept {
        HaylenAudioRecordingFormat result{};
        table->getFormat(self, &result);
        return RecordingClient::Format::fromC(result);
    }

    void start() const noexcept {
        table->start(self);
    }

    void stop() const noexcept {
        table->stop(self);
    }

    [[nodiscard]] std::string_view getFailure() const noexcept {
        return haylen::core::ContractValues::fromC(table->getFailure(self));
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenAudioRecordingTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
