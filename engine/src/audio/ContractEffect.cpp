#include "audio/ContractEffect.hpp"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <span>

namespace haylen::audio {

ContractEffect::ContractEffect(EffectClient effect) noexcept : client(effect) {}

ContractEffect::~ContractEffect() {
    client.release();
}

float ContractEffect::getTail() const noexcept {
    return client.getTail();
}

bool ContractEffect::takeWrongBlock() noexcept {
    return wrongBlock.exchange(false, std::memory_order_acq_rel);
}

void ContractEffect::prepare(std::uint32_t sampleRate, std::uint32_t channels) {
    channelCount = channels;
    client.prepare({.sampleRate = sampleRate, .channels = channels, .maxFrames = kMaxFrames, .next = nullptr});
}

// A block that the effect answers with another size reaches the speakers as silence rather than as samples it never wrote, and the frame thread reports it.
void ContractEffect::process(const float* input, float* output, std::uint32_t frames) noexcept {
    std::uint32_t done = 0;
    while (done < frames) {
        const std::uint32_t count = std::min(frames - done, kMaxFrames);
        const std::size_t samples = static_cast<std::size_t>(count) * channelCount;
        const std::size_t offset = static_cast<std::size_t>(done) * channelCount;
        const std::span<const std::byte> block = std::as_bytes(std::span<const float>(input + offset, samples));

        const std::span<const std::byte> processed = client.process(block, count);
        if (processed.size() == block.size()) {
            std::memcpy(output + offset, processed.data(), processed.size());
        } else {
            std::fill_n(output + offset, samples, 0.0F);
            wrongBlock.store(true, std::memory_order_release);
        }

        done += count;
    }
}

} // namespace haylen::audio
