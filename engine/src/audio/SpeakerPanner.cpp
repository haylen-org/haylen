#include "audio/SpeakerPanner.hpp"

#include <algorithm>

namespace haylen::audio {

SpeakerPanner::SpeakerPanner(const ChannelLayout& value, std::uint32_t sourceChannels) : layout(value), lowFrequency(value.findSpeaker(ChannelLayout::Speaker::LowFrequency)) {
    const std::size_t channels = layout.getChannels();
    const std::size_t placed = channels - (lowFrequency ? 1 : 0);
    downmix = 1.0F / static_cast<float>(std::clamp<std::size_t>(sourceChannels, 2, std::max<std::size_t>(placed, 2)));
    point.resize(channels);
    dryTargets = std::make_unique<std::atomic<float>[]>(channels);
    wetTargets = std::make_unique<std::atomic<float>[]>(channels);
    place(std::nullopt, 0.0F, 0.0F);
}

void SpeakerPanner::place(std::optional<float> azimuth, float spread, float lowFrequencySend) {
    if (azimuth) {
        layout.pan(*azimuth, spread, point);
    }

    for (std::size_t channel = 0; channel < point.size(); ++channel) {
        const bool low = lowFrequency == channel;
        const float keep = low || !azimuth ? 1.0F : 0.0F;
        const float mix = low ? lowFrequencySend : (azimuth ? point[channel] : 0.0F);
        dryTargets[channel].store(keep, std::memory_order_relaxed);
        wetTargets[channel].store(mix, std::memory_order_relaxed);
    }
}

// A chain that the voice joins plays the place at once, without a glide from an earlier one.
void SpeakerPanner::prepare(std::uint32_t, std::uint32_t channels) {
    dry.assign(channels, 0.0F);
    wet.assign(channels, 0.0F);
    dryStep.assign(channels, 0.0F);
    wetStep.assign(channels, 0.0F);
    for (std::size_t channel = 0; channel < channels && channel < point.size(); ++channel) {
        dry[channel] = dryTargets[channel].load(std::memory_order_relaxed);
        wet[channel] = wetTargets[channel].load(std::memory_order_relaxed);
    }
}

void SpeakerPanner::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const std::size_t channels = dry.size();
    if (frames == 0 || channels == 0) {
        return;
    }

    const float glide = 1.0F / static_cast<float>(frames);
    for (std::size_t channel = 0; channel < channels; ++channel) {
        dryStep[channel] = (dryTargets[channel].load(std::memory_order_relaxed) - dry[channel]) * glide;
        wetStep[channel] = (wetTargets[channel].load(std::memory_order_relaxed) - wet[channel]) * glide;
    }

    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float* out = output + static_cast<std::size_t>(frame) * channels;
        float mono = 0.0F;
        for (std::size_t channel = 0; channel < channels; ++channel) {
            mono += lowFrequency == channel ? 0.0F : in[channel];
        }

        mono *= downmix;
        for (std::size_t channel = 0; channel < channels; ++channel) {
            dry[channel] += dryStep[channel];
            wet[channel] += wetStep[channel];
            out[channel] = in[channel] * dry[channel] + mono * wet[channel];
        }
    }
}

} // namespace haylen::audio
