#include "haylen/audio/Gain.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Gain::Gain(const Settings& settings) {
    setVolume(settings.volume);
    setPan(settings.pan);
}

void Gain::describe(core::TypeBuilder<Gain>& type) {
    type.name("Gain").base<Effect>();
    type.property<&Gain::getVolume, &Gain::setVolume>("volume", {.flags = {.animate = true}});
    type.property<&Gain::getPan, &Gain::setPan>("pan", {.flags = {.animate = true}});
}

void Gain::setVolume(float value) {
    EffectRules::requireRange(value, 0.0F, 16.0F, "A gain volume must be from 0 to 16.");
    volume.store(value, std::memory_order_relaxed);
}

void Gain::setPan(float value) {
    EffectRules::requireRange(value, -1.0F, 1.0F, "A gain pan must be from -1 to 1.");
    pan.store(value, std::memory_order_relaxed);
}

void Gain::prepare(std::uint32_t, std::uint32_t count) {
    channels = count;
    const Levels levels = getLevels();
    left = levels.left;
    right = levels.right;
    center = levels.center;
}

// The pan follows the law of equal power, scaled so the middle keeps the volume on both sides.
Gain::Levels Gain::getLevels() const noexcept {
    const float level = getVolume();
    const float angle = (getPan() + 1.0F) * std::numbers::pi_v<float> / 4.0F;
    return {.left = std::cos(angle) * std::numbers::sqrt2_v<float> * level, .right = std::sin(angle) * std::numbers::sqrt2_v<float> * level, .center = level};
}

// The levels glide from the ones the last block ended with to the new ones across the block.
void Gain::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const Levels target = getLevels();
    const bool stereo = channels >= 2;
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float share = static_cast<float>(frame + 1) / static_cast<float>(frames);
        const float leftLevel = left + (target.left - left) * share;
        const float rightLevel = right + (target.right - right) * share;
        const float centerLevel = center + (target.center - center) * share;
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            const bool panned = stereo && channel < 2;
            const float level = panned ? (channel == 0 ? leftLevel : rightLevel) : centerLevel;
            out[channel] = in[channel] * level;
        }
    }

    left = target.left;
    right = target.right;
    center = target.center;
}

} // namespace haylen::audio
