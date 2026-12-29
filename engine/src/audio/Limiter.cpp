#include "haylen/audio/Limiter.hpp"

#include <algorithm>
#include <cmath>

#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Limiter::Limiter(const Settings& settings) {
    setThreshold(settings.threshold);
    setRelease(settings.release);
}

void Limiter::describe(core::TypeBuilder<Limiter>& type) {
    type.name("Limiter").base<Effect>();
    type.property<&Limiter::getThreshold, &Limiter::setThreshold>("threshold", {.flags = {.animate = true}});
    type.property<&Limiter::getRelease, &Limiter::setRelease>("release", {.flags = {.animate = true}});
    type.property<&Limiter::getReduction>("reduction");
}

void Limiter::setThreshold(float value) {
    EffectRules::requireRange(value, -60.0F, 0.0F, "A limiter threshold must be from -60 to 0 decibels.");
    threshold.store(value, std::memory_order_relaxed);
}

void Limiter::setRelease(float value) {
    EffectRules::requireRange(value, 0.0F, 10.0F, "A limiter release must be from 0 to 10 seconds.");
    release.store(value, std::memory_order_relaxed);
}

void Limiter::prepare(std::uint32_t rate, std::uint32_t count) {
    sampleRate = static_cast<float>(rate);
    channels = count;
    gain = 1.0F;
    reductionOut.store(0.0F, std::memory_order_relaxed);
}

// The gain of a frame never lets its loudest channel pass the threshold, so the output stays under it whatever the input, and between peaks it recovers by a share of the way to 1 on every frame.
void Limiter::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float level = std::pow(10.0F, getThreshold() / 20.0F);
    const float seconds = getRelease();
    const float recovery = seconds > 0.0F ? 1.0F - std::exp(-1.0F / (seconds * sampleRate)) : 1.0F;
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float peak = 0.0F;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            peak = std::max(peak, std::abs(in[channel]));
        }

        gain += (1.0F - gain) * recovery;
        if (peak * gain > level) {
            gain = level / peak;
        }

        float* out = output + static_cast<std::size_t>(frame) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            out[channel] = in[channel] * gain;
        }
    }

    reductionOut.store(gain < 1.0F ? -20.0F * std::log10(gain) : 0.0F, std::memory_order_relaxed);
}

} // namespace haylen::audio
