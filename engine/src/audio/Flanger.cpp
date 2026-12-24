#include "haylen/audio/Flanger.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "audio/DelayLine.hpp"
#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Flanger::Flanger(const Settings& settings) : line(std::make_unique<DelayLine>()) {
    setRate(settings.rate);
    setDepth(settings.depth);
    setDelay(settings.delay);
    setFeedback(settings.feedback);
    setWet(settings.wet);
    setDry(settings.dry);
}

void Flanger::setRate(float value) {
    EffectRules::requireRange(value, 0.01F, 10.0F, "A flanger rate must be from 0.01 to 10 hertz.");
    rate.store(value, std::memory_order_relaxed);
}

void Flanger::setDepth(float value) {
    EffectRules::requireRange(value, 0.0F, 0.005F, "A flanger depth must be from 0 to 0.005 seconds.");
    depth.store(value, std::memory_order_relaxed);
}

void Flanger::setDelay(float value) {
    EffectRules::requireRange(value, 0.0005F, 0.01F, "A flanger delay must be from 0.0005 to 0.01 seconds.");
    delay.store(value, std::memory_order_relaxed);
}

void Flanger::setFeedback(float value) {
    EffectRules::requireRange(value, -0.95F, 0.95F, "A flanger feedback must be from -0.95 to 0.95.");
    feedback.store(value, std::memory_order_relaxed);
}

void Flanger::setWet(float value) {
    EffectRules::requireLevel(value, "A flanger wet level must be 0 or more.");
    wet.store(value, std::memory_order_relaxed);
}

void Flanger::setDry(float value) {
    EffectRules::requireLevel(value, "A flanger dry level must be 0 or more.");
    dry.store(value, std::memory_order_relaxed);
}

Flanger::~Flanger() = default;

void Flanger::describe(core::TypeBuilder<Flanger>& type) {
    type.name("Flanger").base<Effect>();
    type.property<&Flanger::getRate, &Flanger::setRate>("rate", {.flags = {.animate = true}});
    type.property<&Flanger::getDepth, &Flanger::setDepth>("depth", {.flags = {.animate = true}});
    type.property<&Flanger::getDelay, &Flanger::setDelay>("delay", {.flags = {.animate = true}});
    type.property<&Flanger::getFeedback, &Flanger::setFeedback>("feedback", {.flags = {.animate = true}});
    type.property<&Flanger::getWet, &Flanger::setWet>("wet", {.flags = {.animate = true}});
    type.property<&Flanger::getDry, &Flanger::setDry>("dry", {.flags = {.animate = true}});
}

// The line holds the longest delay that the settings allow, so a delay or a depth that changes while it plays never reads past it.
void Flanger::prepare(std::uint32_t mixerRate, std::uint32_t count) {
    sampleRate = static_cast<float>(mixerRate);
    channels = count;
    line->prepare(count, static_cast<std::size_t>(kLongest * sampleRate) + 2);
    fed.assign(count, 0.0F);
    phase = 0.0;
}

// The feedback rings for as many passes as it takes to fall 60 decibels.
float Flanger::getTail() const noexcept {
    const float pass = getDelay() + getDepth();
    const float loop = std::abs(getFeedback());
    return loop > 0.0F ? pass * (1.0F + std::log(kSilence) / std::log(loop)) : pass;
}

// The copy reads the line before the frame joins it, one frame closer than the delay since the newest frame of the line is the one before, and the frame joins it with the copy fed back, so the notches sharpen as the feedback grows.
void Flanger::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float base = getDelay() * sampleRate - 1.0F;
    const float swing = getDepth() * sampleRate;
    const double step = static_cast<double>(getRate()) / static_cast<double>(sampleRate);
    const float loop = getFeedback();
    const float wetLevel = getWet();
    const float dryLevel = getDry();
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            const auto wave = static_cast<float>(std::sin((phase + static_cast<double>(channel) * 0.25) * 2.0 * std::numbers::pi));
            const float delayed = line->read(channel, base + swing * (1.0F + wave) * 0.5F);
            fed[channel] = in[channel] + delayed * loop;
            out[channel] = in[channel] * dryLevel + delayed * wetLevel;
        }

        line->write(fed.data());
        phase += step;
        phase -= std::floor(phase);
    }
}

} // namespace haylen::audio
