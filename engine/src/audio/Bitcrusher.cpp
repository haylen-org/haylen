#include "haylen/audio/Bitcrusher.hpp"

#include <algorithm>
#include <cmath>

#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Bitcrusher::Bitcrusher(const Settings& settings) {
    setBits(settings.bits);
    setDownsample(settings.downsample);
    setWet(settings.wet);
    setDry(settings.dry);
}

void Bitcrusher::describe(core::TypeBuilder<Bitcrusher>& type) {
    type.name("Bitcrusher").base<Effect>();
    type.property<&Bitcrusher::getBits, &Bitcrusher::setBits>("bits", {.flags = {.animate = true}});
    type.property<&Bitcrusher::getDownsample, &Bitcrusher::setDownsample>("downsample", {.flags = {.animate = true}});
    type.property<&Bitcrusher::getWet, &Bitcrusher::setWet>("wet", {.flags = {.animate = true}});
    type.property<&Bitcrusher::getDry, &Bitcrusher::setDry>("dry", {.flags = {.animate = true}});
}

void Bitcrusher::setBits(float value) {
    EffectRules::requireRange(value, 1.0F, 24.0F, "A bitcrusher must keep from 1 to 24 bits.");
    bits.store(value, std::memory_order_relaxed);
}

void Bitcrusher::setDownsample(float value) {
    EffectRules::requireRange(value, 1.0F, 64.0F, "A bitcrusher downsample factor must be from 1 to 64.");
    downsample.store(value, std::memory_order_relaxed);
}

void Bitcrusher::setWet(float value) {
    EffectRules::requireLevel(value, "A bitcrusher wet level must be 0 or more.");
    wet.store(value, std::memory_order_relaxed);
}

void Bitcrusher::setDry(float value) {
    EffectRules::requireLevel(value, "A bitcrusher dry level must be 0 or more.");
    dry.store(value, std::memory_order_relaxed);
}

void Bitcrusher::prepare(std::uint32_t, std::uint32_t count) {
    channels = count;
    held.assign(count, 0.0F);
    hold = 0.0F;
}

// A held sample lasts for the frames of the downsample factor, which a fractional factor spreads over its frames, and keeps the levels of the bits.
void Bitcrusher::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float levels = std::exp2(getBits() - 1.0F);
    const float factor = getDownsample();
    const float wetLevel = getWet();
    const float dryLevel = getDry();
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        if (hold <= 0.0F) {
            for (std::uint32_t channel = 0; channel < channels; ++channel) {
                held[channel] = std::round(in[channel] * levels) / levels;
            }
            hold += factor;
        }

        hold -= 1.0F;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            out[channel] = held[channel] * wetLevel + in[channel] * dryLevel;
        }
    }
}

} // namespace haylen::audio
