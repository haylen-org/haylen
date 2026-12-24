#include "haylen/audio/Distortion.hpp"

#include <algorithm>
#include <cmath>

#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Distortion::Distortion(const Settings& settings) {
    setShape(settings.shape);
    setDrive(settings.drive);
    setWet(settings.wet);
    setDry(settings.dry);
}

void Distortion::describe(core::TypeBuilder<Distortion>& type) {
    type.name("Distortion").base<Effect>();
    type.property<&Distortion::getShape, &Distortion::setShape>("shape");
    type.property<&Distortion::getDrive, &Distortion::setDrive>("drive", {.flags = {.animate = true}});
    type.property<&Distortion::getWet, &Distortion::setWet>("wet", {.flags = {.animate = true}});
    type.property<&Distortion::getDry, &Distortion::setDry>("dry", {.flags = {.animate = true}});
}

void Distortion::setDrive(float value) {
    EffectRules::requireRange(value, 0.0F, 48.0F, "A distortion drive must be from 0 to 48 decibels.");
    drive.store(value, std::memory_order_relaxed);
}

void Distortion::setWet(float value) {
    EffectRules::requireLevel(value, "A distortion wet level must be 0 or more.");
    wet.store(value, std::memory_order_relaxed);
}

void Distortion::setDry(float value) {
    EffectRules::requireLevel(value, "A distortion dry level must be 0 or more.");
    dry.store(value, std::memory_order_relaxed);
}

void Distortion::prepare(std::uint32_t, std::uint32_t count) {
    channels = count;
}

// The drive lifts the input into the curve, whose output never passes full scale.
void Distortion::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float gain = std::pow(10.0F, getDrive() / 20.0F);
    const bool soft = getShape() == Shape::Soft;
    const float wetLevel = getWet();
    const float dryLevel = getDry();
    const std::size_t samples = static_cast<std::size_t>(frames) * channels;
    for (std::size_t index = 0; index < samples; ++index) {
        const float driven = input[index] * gain;
        const float shaped = soft ? std::tanh(driven) : std::clamp(driven, -1.0F, 1.0F);
        output[index] = shaped * wetLevel + input[index] * dryLevel;
    }
}

} // namespace haylen::audio
