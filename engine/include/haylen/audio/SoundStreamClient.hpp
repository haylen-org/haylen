// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `1ded77f47a5d07d3d5cff083964573e17cddd8301f532f108cac1dfb20ff58a3`.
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
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_SOUND_STREAM_FORMAT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.SoundStream.Format";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        std::uint64_t frames{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioSoundStreamFormat toC(const Format& value) noexcept {
            HaylenAudioSoundStreamFormat result{};
            result.header.type = kType;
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

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getFormat == nullptr) {
            return "the function \"getFormat\"";
        }
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        if (table->seek == nullptr) {
            return "the function \"seek\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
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
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenAudioSoundStreamTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
