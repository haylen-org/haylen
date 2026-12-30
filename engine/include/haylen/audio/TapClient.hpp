// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `1cd05f43f112842841c572d51c93da32cae6025754f696ddbde700dcb4c9c84e`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Tap`, which calls the table of its provider. A tap on the mix as it leaves for the output, or on one bus of the mixer after its effects, which hears each block at the sample rate and in the channels of the mixer, such as to record the sound of the app, to draw its music or to send it to a plugin. The mix never waits for a tap and drops what does not fit.
class TapClient final {
  public:
    // The format of the frames of a tap.
    struct Format {
        static constexpr std::uint64_t kType = HAYLEN_AUDIO_TAP_FORMAT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.audio.Tap.Format";

        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioTapFormat toC(const Format& value) noexcept {
            HaylenAudioTapFormat result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioTapFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Tap";

    TapClient() = default;
    explicit TapClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioTapTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->read == nullptr) {
            return "the function \"read\"";
        }
        if (table->getDroppedFrames == nullptr) {
            return "the function \"getDroppedFrames\"";
        }
        if (table->getFormat == nullptr) {
            return "the function \"getFormat\"";
        }
        if (table->getAvailableFrames == nullptr) {
            return "the function \"getAvailableFrames\"";
        }
        if (table->isOpen == nullptr) {
            return "the function \"isOpen\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t read(varn_dataview* target) const noexcept {
        return table->read(self, target);
    }

    [[nodiscard]] std::uint64_t getDroppedFrames() const noexcept {
        return table->getDroppedFrames(self);
    }

    [[nodiscard]] TapClient::Format getFormat() const noexcept {
        HaylenAudioTapFormat result{};
        table->getFormat(self, &result);
        return TapClient::Format::fromC(result);
    }

    [[nodiscard]] std::uint64_t getAvailableFrames() const noexcept {
        return table->getAvailableFrames(self);
    }

    [[nodiscard]] bool isOpen() const noexcept {
        return table->isOpen(self);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenAudioTapTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
