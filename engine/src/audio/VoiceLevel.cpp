#include "audio/VoiceLevel.hpp"

#include <algorithm>
#include <cstddef>

namespace haylen::audio {

void VoiceLevel::place(float volume, float pan) noexcept {
    balance.store({.volume = volume, .pan = pan}, std::memory_order_relaxed);
}

void VoiceLevel::prepare(std::uint32_t sampleRate, std::uint32_t count) {
    channels = count;
    glideFrames = static_cast<std::uint32_t>(kGlideSeconds * static_cast<float>(sampleRate));
}

void VoiceLevel::takeChanges() noexcept {
    const Balance asked = balance.load(std::memory_order_relaxed);
    const float pan = channels > 1 ? asked.pan : 0.0F;
    const float leftLevel = asked.volume * (1.0F - std::max(pan, 0.0F));
    const float rightLevel = asked.volume * (1.0F + std::min(pan, 0.0F));
    if (leftLevel == left.getTarget() && rightLevel == right.getTarget() && asked.volume == rest.getTarget()) {
        return;
    }

    const std::uint32_t frames = silent ? 0 : glideFrames;
    left.moveTo(leftLevel, frames);
    right.moveTo(rightLevel, frames);
    rest.moveTo(asked.volume, frames);
}

void VoiceLevel::process(const float* input, float* output, std::uint32_t frames) noexcept {
    takeChanges();

    const std::size_t samples = static_cast<std::size_t>(frames) * channels;
    const bool moving = left.isMoving();
    if (!moving && left.getValue() == right.getValue()) {
        std::transform(input, input + samples, output, [gain = rest.getValue()](float sample) { return sample * gain; });
    } else {
        for (std::uint32_t frame = 0; frame < frames; ++frame) {
            const float* const in = input + static_cast<std::size_t>(frame) * channels;
            float* const out = output + static_cast<std::size_t>(frame) * channels;
            const float others = rest.advance();
            std::transform(in, in + channels, out, [others](float sample) { return sample * others; });
            out[0] = in[0] * left.advance();
            if (channels > 1) {
                out[1] = in[1] * right.advance();
            }
        }
    }

    const float* const last = input + samples - channels;
    silent = std::all_of(last, last + channels, [](float sample) { return sample == 0.0F; });
}

} // namespace haylen::audio
