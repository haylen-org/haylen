#include "haylen/audio/Compressor.hpp"

#include <algorithm>
#include <cmath>

#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Compressor::Compressor(const Settings& settings) {
    setThreshold(settings.threshold);
    setRatio(settings.ratio);
    setKnee(settings.knee);
    setAttack(settings.attack);
    setRelease(settings.release);
    setMakeup(settings.makeup);
}

void Compressor::describe(core::TypeBuilder<Compressor>& type) {
    type.name("Compressor").base<Effect>();
    type.property<&Compressor::getThreshold, &Compressor::setThreshold>("threshold", {.flags = {.animate = true}});
    type.property<&Compressor::getRatio, &Compressor::setRatio>("ratio", {.flags = {.animate = true}});
    type.property<&Compressor::getKnee, &Compressor::setKnee>("knee", {.flags = {.animate = true}});
    type.property<&Compressor::getAttack, &Compressor::setAttack>("attack", {.flags = {.animate = true}});
    type.property<&Compressor::getRelease, &Compressor::setRelease>("release", {.flags = {.animate = true}});
    type.property<&Compressor::getMakeup, &Compressor::setMakeup>("makeup", {.flags = {.animate = true}});
    type.property<&Compressor::getReduction>("reduction");
}

void Compressor::setThreshold(float value) {
    EffectRules::requireRange(value, -60.0F, 0.0F, "A compressor threshold must be from -60 to 0 decibels.");
    threshold.store(value, std::memory_order_relaxed);
}

void Compressor::setRatio(float value) {
    EffectRules::requireRange(value, 1.0F, 20.0F, "A compressor ratio must be from 1 to 20.");
    ratio.store(value, std::memory_order_relaxed);
}

void Compressor::setKnee(float value) {
    EffectRules::requireRange(value, 0.0F, 24.0F, "A compressor knee must be from 0 to 24 decibels.");
    knee.store(value, std::memory_order_relaxed);
}

void Compressor::setAttack(float value) {
    EffectRules::requireRange(value, 0.0F, 1.0F, "A compressor attack must be from 0 to 1 second.");
    attack.store(value, std::memory_order_relaxed);
}

void Compressor::setRelease(float value) {
    EffectRules::requireRange(value, 0.0F, 5.0F, "A compressor release must be from 0 to 5 seconds.");
    release.store(value, std::memory_order_relaxed);
}

void Compressor::setMakeup(float value) {
    EffectRules::requireRange(value, 0.0F, 24.0F, "A compressor makeup gain must be from 0 to 24 decibels.");
    makeup.store(value, std::memory_order_relaxed);
}

// The soft knee is the quadratic curve that joins the flat line under the threshold to the slope above it across the width of the knee.
float Compressor::reductionOf(float level, float limit, float slope, float width) noexcept {
    const float over = level - limit;
    if (2.0F * over <= -width) {
        return 0.0F;
    }
    if (2.0F * over < width) {
        const float into = over + width / 2.0F;
        return (1.0F - slope) * into * into / (2.0F * width);
    }

    return (1.0F - slope) * over;
}

void Compressor::prepare(std::uint32_t rate, std::uint32_t count) {
    sampleRate = static_cast<float>(rate);
    channels = count;
    reduction = 0.0F;
    reductionOut.store(0.0F, std::memory_order_relaxed);
}

// The reduction of each frame moves toward what the curve asks by a share of the way, quickly while the gain falls and slowly while it comes back.
void Compressor::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float limit = getThreshold();
    const float slope = 1.0F / getRatio();
    const float width = getKnee();
    const float attackSeconds = getAttack();
    const float releaseSeconds = getRelease();
    const float falling = attackSeconds > 0.0F ? std::exp(-1.0F / (attackSeconds * sampleRate)) : 0.0F;
    const float rising = releaseSeconds > 0.0F ? std::exp(-1.0F / (releaseSeconds * sampleRate)) : 0.0F;
    const float lift = getMakeup();

    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float peak = 0.0F;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            peak = std::max(peak, std::abs(in[channel]));
        }

        const float level = 20.0F * std::log10(std::max(peak, 1e-6F));
        const float wanted = reductionOf(level, limit, slope, width);
        const float share = wanted > reduction ? falling : rising;
        reduction = wanted + (reduction - wanted) * share;

        const float gain = std::pow(10.0F, (lift - reduction) / 20.0F);
        float* out = output + static_cast<std::size_t>(frame) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            out[channel] = in[channel] * gain;
        }
    }

    reductionOut.store(reduction, std::memory_order_relaxed);
}

} // namespace haylen::audio
