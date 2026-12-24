#include "haylen/audio/EarlyReflections.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "audio/EffectRules.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

EarlyReflections::EarlyReflections(const Settings& settings) : roomSize(settings.roomSize), damping(settings.damping), wet(settings.wet), dry(settings.dry) {
    requireRoomSize(settings.roomSize);
    requireShare(settings.damping, "damping");
    EffectRules::requireLevel(settings.wet, "Early reflections need a wet level of 0 or more.");
    EffectRules::requireLevel(settings.dry, "Early reflections need a dry level of 0 or more.");
}

void EarlyReflections::describe(core::TypeBuilder<EarlyReflections>& type) {
    type.name("EarlyReflections").base<Effect>();
    type.property<&EarlyReflections::getRoomSize, &EarlyReflections::setRoomSize>("roomSize", {.flags = {.animate = true}});
    type.property<&EarlyReflections::getDamping, &EarlyReflections::setDamping>("damping", {.flags = {.animate = true}});
    type.property<&EarlyReflections::getWet, &EarlyReflections::setWet>("wet", {.flags = {.animate = true}});
    type.property<&EarlyReflections::getDry, &EarlyReflections::setDry>("dry", {.flags = {.animate = true}});
}

void EarlyReflections::setRoomSize(float value) {
    requireRoomSize(value);
    roomSize.store(value, std::memory_order_relaxed);
}

void EarlyReflections::setDamping(float value) {
    requireShare(value, "damping");
    damping.store(value, std::memory_order_relaxed);
}

void EarlyReflections::setWet(float value) {
    EffectRules::requireLevel(value, "Early reflections need a wet level of 0 or more.");
    wet.store(value, std::memory_order_relaxed);
}

void EarlyReflections::setDry(float value) {
    EffectRules::requireLevel(value, "Early reflections need a dry level of 0 or more.");
    dry.store(value, std::memory_order_relaxed);
}

// The tail covers the channel that hears the reflections latest on the widest layout.
float EarlyReflections::getTail() const noexcept {
    return 2.0F * getRoomSize() / kSpeedOfSound * (1.0F + kChannelSpread * static_cast<float>(kWidestLayout - 1));
}

void EarlyReflections::requireRoomSize(float value) {
    if (!(value >= kMinRoomSize && value <= kMaxRoomSize)) {
        throw std::invalid_argument("Early reflections need a room size from 1 to 100 meters.");
    }
}

void EarlyReflections::requireShare(float value, const char* name) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument(std::string("Early reflections need a ") + name + " from 0 to 1.");
    }
}

// The ring holds the latest reflection of the largest room on the channel that hears it latest.
void EarlyReflections::prepare(std::uint32_t rate, std::uint32_t count) {
    sampleRate = static_cast<float>(rate);
    channels = count;
    const float longest = 2.0F * kMaxRoomSize / kSpeedOfSound * (1.0F + kChannelSpread * static_cast<float>(count));
    ringFrames = static_cast<std::size_t>(std::ceil(longest * sampleRate)) + 2;
    ring.assign(ringFrames * channels, 0.0F);
    writeFrame = 0;
    lowPass.assign(channels, 0.0F);
}

void EarlyReflections::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const float crossing = 2.0F * getRoomSize() / kSpeedOfSound * sampleRate;
    const float smoothing = 1.0F - 0.9F * getDamping();
    const float wetLevel = getWet();
    const float dryLevel = getDry();
    const auto lastFrame = static_cast<float>(ringFrames - 2);

    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const std::size_t sample = static_cast<std::size_t>(frame) * channels;
        const std::size_t written = writeFrame * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            ring[written + channel] = input[sample + channel];
        }

        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            const float spread = 1.0F + kChannelSpread * static_cast<float>(channel);
            float reflected = 0.0F;
            for (std::size_t tap = 0; tap < kTaps; ++tap) {
                const auto delay = static_cast<std::size_t>(std::clamp(kTapTimes[tap] * crossing * spread, 1.0F, lastFrame));
                const std::size_t read = (writeFrame + ringFrames - delay) % ringFrames;
                reflected += ring[read * channels + channel] * kTapLevels[tap];
            }

            lowPass[channel] += smoothing * (reflected - lowPass[channel]);
            output[sample + channel] = input[sample + channel] * dryLevel + lowPass[channel] * wetLevel;
        }

        writeFrame = (writeFrame + 1) % ringFrames;
    }
}

} // namespace haylen::audio
