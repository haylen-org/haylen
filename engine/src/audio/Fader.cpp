#include "audio/Fader.hpp"

#include <algorithm>
#include <cstddef>

namespace haylen::audio {

Fader::Fader(float volume, bool mute) noexcept : muted(mute), level(volume), opening(mute ? 0.0F : 1.0F) {}

void Fader::fadeTo(float target, float seconds) noexcept {
    const auto frames = static_cast<std::uint32_t>(seconds * static_cast<float>(sampleRate));
    asked.store({.target = target, .frames = frames}, std::memory_order_relaxed);
}

void Fader::setMuted(bool value) noexcept {
    muted.store(value, std::memory_order_relaxed);
}

void Fader::prepare(std::uint32_t rate, std::uint32_t count) {
    sampleRate = rate;
    channels = count;
}

void Fader::takeChanges() noexcept {
    const auto glide = silent ? 0U : static_cast<std::uint32_t>(kGlideSeconds * static_cast<float>(sampleRate));
    const Fade fade = asked.exchange(Fade{}, std::memory_order_relaxed);
    if (fade.frames != Fade::kNone) {
        level.moveTo(fade.target, fade.frames == 0 ? glide : fade.frames);
    }

    const float open = muted.load(std::memory_order_relaxed) ? 0.0F : 1.0F;
    if (open != opening.getTarget()) {
        opening.moveTo(open, glide);
    }
}

void Fader::process(const float* input, float* output, std::uint32_t frames) noexcept {
    takeChanges();

    const std::size_t samples = static_cast<std::size_t>(frames) * channels;
    if (!level.isMoving() && !opening.isMoving()) {
        const float gain = level.getValue() * opening.getValue();
        std::transform(input, input + samples, output, [gain](float sample) { return sample * gain; });
    } else {
        for (std::uint32_t frame = 0; frame < frames; ++frame) {
            const float gain = level.advance() * opening.advance();
            const float* const in = input + static_cast<std::size_t>(frame) * channels;
            std::transform(in, in + channels, output + static_cast<std::size_t>(frame) * channels, [gain](float sample) { return sample * gain; });
        }
    }

    const float* const last = input + samples - channels;
    silent = std::all_of(last, last + channels, [](float sample) { return sample == 0.0F; });
}

} // namespace haylen::audio
