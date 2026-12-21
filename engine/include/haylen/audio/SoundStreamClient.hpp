// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `2f66fbbb4b3026473b38d4791beb9bafbec067dbbbef44f4520bdf318d624d53`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.SoundStream`, which calls the table of its provider. Frames of a sound or a file that decode one block after another into 32-bit floats interleaved by channel, in the channels and the sample rate of the sound, which one thread at a time reads.
class SoundStreamClient final {
  public:
    // What a stream decodes.
    struct Format {
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        std::uint64_t frames{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSoundStreamFormat toC(const Format& value) noexcept {
            HaylenAudioSoundStreamFormat result{};
            result.header.type = HAYLEN_AUDIO_SOUND_STREAM_FORMAT_TYPE;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.frames = value.frames;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioSoundStreamFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.frames = value.frames;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.SoundStream";

    SoundStreamClient() = default;
    explicit SoundStreamClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioSoundStreamTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SoundStreamClient::Format getFormat() const noexcept {
        HaylenAudioSoundStreamFormat result{};
        table->getFormat(self, &result);
        return SoundStreamClient::Format::fromC(result);
    }

    [[nodiscard]] std::uint64_t read(varn_dataview* target) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->read(self, target, &result, failure.getError());
        failure.check(code, kName, "read");
        return result;
    }

    void seek(std::uint64_t frame) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->seek(self, frame, failure.getError());
        failure.check(code, kName, "seek");
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenAudioSoundStreamTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
