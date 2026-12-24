#include "haylen/audio/Chorus.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "audio/DelayLine.hpp"
#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Chorus::Chorus(const Settings& settings) : line(std::make_unique<DelayLine>()) {
    setRate(settings.rate);
    setDepth(settings.depth);
    setDelay(settings.delay);
    setWet(settings.wet);
    setDry(settings.dry);
}

void Chorus::setRate(float value) {
    EffectRules::requireRange(value, 0.01F, 10.0F, "A chorus rate must be from 0.01 to 10 hertz.");
    rate.store(value, std::memory_order_relaxed);
}

void Chorus::setDepth(float value) {
    EffectRules::requireRange(value, 0.0F, 0.01F, "A chorus depth must be from 0 to 0.01 seconds.");
    depth.store(value, std::memory_order_relaxed);
}

void Chorus::setDelay(float value) {
    EffectRules::requireRange(value, 0.005F, 0.05F, "A chorus delay must be from 0.005 to 0.05 seconds.");
    delay.store(value, std::memory_order_relaxed);
}

void Chorus::setWet(float value) {
    EffectRules::requireLevel(value, "A chorus wet level must be 0 or more.");
    wet.store(value, std::memory_order_relaxed);
}

void Chorus::setDry(float value) {
    EffectRules::requireLevel(value, "A chorus dry level must be 0 or more.");
    dry.store(value, std::memory_order_relaxed);
}

Chorus::~Chorus() = default;

void Chorus::describe(core::TypeBuilder<Chorus>& type) {
    type.name("Chorus").base<Effect>();
    type.property<&Chorus::getRate, &Chorus::setRate>("rate", {.flags = {.animate = true}});
    type.property<&Chorus::getDepth, &Chorus::setDepth>("depth", {.flags = {.animate = true}});
    type.property<&Chorus::getDelay, &Chorus::setDelay>("delay", {.flags = {.animate = true}});
    type.property<&Chorus::getWet, &Chorus::setWet>("wet", {.flags = {.animate = true}});
    type.property<&Chorus::getDry, &Chorus::setDry>("dry", {.flags = {.animate = true}});
}

// The line holds the longest delay that the settings allow, so a delay or a depth that changes while it plays never reads past it.
void Chorus::prepare(std::uint32_t mixerRate, std::uint32_t count) {
    sampleRate = static_cast<float>(mixerRate);
    channels = count;
    line->prepare(count, static_cast<std::size_t>(kLongest * sampleRate) + 2);
    phase = 0.0;
}

float Chorus::getTail() const noexcept {
    return getDelay() + getDepth();
}

// Each copy reads the line where the slow wave puts it, a third of a turn from the next copy and a quarter of a turn further on every other channel.
void Chorus::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float base = getDelay() * sampleRate;
    const float swing = getDepth() * sampleRate;
    const double step = static_cast<double>(getRate()) / static_cast<double>(sampleRate);
    const float wetLevel = getWet() / static_cast<float>(kCopies);
    const float dryLevel = getDry();
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        line->write(in);
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            float copies = 0.0F;
            for (std::uint32_t copy = 0; copy < kCopies; ++copy) {
                const double turn = phase + static_cast<double>(copy) / kCopies + static_cast<double>(channel) * 0.25;
                const auto wave = static_cast<float>(std::sin(turn * 2.0 * std::numbers::pi));
                copies += line->read(channel, base + swing * (1.0F + wave) * 0.5F);
            }

            out[channel] = in[channel] * dryLevel + copies * wetLevel;
        }

        phase += step;
        phase -= std::floor(phase);
    }
}

} // namespace haylen::audio
