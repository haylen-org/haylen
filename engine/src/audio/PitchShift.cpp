#include "haylen/audio/PitchShift.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "audio/DelayLine.hpp"
#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

PitchShift::PitchShift(const Settings& settings) : line(std::make_unique<DelayLine>()) {
    setSemitones(settings.semitones);
    setWindow(settings.window);
    setWet(settings.wet);
    setDry(settings.dry);
}

void PitchShift::setSemitones(float value) {
    EffectRules::requireRange(value, -24.0F, 24.0F, "A pitch shift must be from -24 to 24 semitones.");
    semitones.store(value, std::memory_order_relaxed);
}

void PitchShift::setWindow(float value) {
    EffectRules::requireRange(value, 0.01F, 0.2F, "A pitch shift window must be from 0.01 to 0.2 seconds.");
    window.store(value, std::memory_order_relaxed);
}

void PitchShift::setWet(float value) {
    EffectRules::requireLevel(value, "A pitch shift wet level must be 0 or more.");
    wet.store(value, std::memory_order_relaxed);
}

void PitchShift::setDry(float value) {
    EffectRules::requireLevel(value, "A pitch shift dry level must be 0 or more.");
    dry.store(value, std::memory_order_relaxed);
}

PitchShift::~PitchShift() = default;

void PitchShift::describe(core::TypeBuilder<PitchShift>& type) {
    type.name("PitchShift").base<Effect>();
    type.property<&PitchShift::getSemitones, &PitchShift::setSemitones>("semitones", {.flags = {.animate = true}});
    type.property<&PitchShift::getWindow, &PitchShift::setWindow>("window", {.flags = {.animate = true}});
    type.property<&PitchShift::getWet, &PitchShift::setWet>("wet", {.flags = {.animate = true}});
    type.property<&PitchShift::getDry, &PitchShift::setDry>("dry", {.flags = {.animate = true}});
}

// The line holds the longest window that the settings allow, so a window that changes while it plays never reads past it.
void PitchShift::prepare(std::uint32_t mixerRate, std::uint32_t count) {
    sampleRate = static_cast<float>(mixerRate);
    channels = count;
    line->prepare(count, static_cast<std::size_t>(kLongestWindow * sampleRate) + 2);
    phase = 0.0;
}

float PitchShift::getTail() const noexcept {
    return getWindow();
}

// Two read heads half a window apart move through the window at the speed that the new pitch asks, and each fades in and out over its pass, so their gains always add up to 1.
void PitchShift::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float span = getWindow() * sampleRate;
    const double ratio = std::exp2(static_cast<double>(getSemitones()) / 12.0);
    const double step = (1.0 - ratio) / static_cast<double>(span);
    const float wetLevel = getWet();
    const float dryLevel = getDry();
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        line->write(in);
        const auto first = static_cast<float>(phase);
        const float second = first < 0.5F ? first + 0.5F : first - 0.5F;
        const float firstGain = std::sin(first * std::numbers::pi_v<float>);
        const float secondGain = std::sin(second * std::numbers::pi_v<float>);
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            const float shifted = line->read(channel, first * span) * firstGain * firstGain + line->read(channel, second * span) * secondGain * secondGain;
            out[channel] = in[channel] * dryLevel + shifted * wetLevel;
        }

        phase += step;
        phase -= std::floor(phase);
    }
}

} // namespace haylen::audio
