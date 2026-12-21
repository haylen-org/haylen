// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `dbd552d3e30c71d3ced10d5ad09d9517345bebfbfbb029d22d73133055444340`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The client of the interface `haylen.audio.Effect`, which calls the table of its provider. Processes the sound of one voice or one bus inside the mixer, such as an effect that a plugin writes. The mixer prepares it on the frame thread each time it joins a voice or a bus, and processes it on the thread that mixes, where it neither allocates nor locks.
class EffectClient final {
  public:
    // The format of the frames that an effect processes.
    struct Format {
        std::uint32_t sampleRate{};
        std::uint32_t channels{};
        std::uint32_t maxFrames{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAudioEffectFormat toC(const Format& value) noexcept {
            HaylenAudioEffectFormat result{};
            result.header.type = HAYLEN_AUDIO_EFFECT_FORMAT_TYPE;
            result.header.next = value.next;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.maxFrames = value.maxFrames;
            return result;
        }
        [[nodiscard]] static Format fromC(const HaylenAudioEffectFormat& value) noexcept {
            Format result;
            result.sampleRate = value.sampleRate;
            result.channels = value.channels;
            result.maxFrames = value.maxFrames;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.audio.Effect";

    EffectClient() = default;
    explicit EffectClient(HaylenObject object) noexcept : table(static_cast<const HaylenAudioEffectTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void prepare(const EffectClient::Format& format) const {
        const HaylenAudioEffectFormat formatValue = EffectClient::Format::toC(format);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepare(self, &formatValue, failure.getError());
        failure.check(code, kName, "prepare");
    }

    [[nodiscard]] std::span<const std::byte> process(std::span<const std::byte> input, std::uint32_t frames) const noexcept {
        return haylen::core::ContractValues::fromC(table->process(self, haylen::core::ContractValues::toC(input), frames));
    }

    [[nodiscard]] float getTail() const noexcept {
        return table->getTail(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenAudioEffectTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::audio
