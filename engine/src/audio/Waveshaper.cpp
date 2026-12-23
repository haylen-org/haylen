#include "audio/Waveshaper.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace haylen::audio {

// The distortion runs from none at 0 to a clip at 1, where its drive stays finite.
Waveshaper::Waveshaper(std::span<const float> shape, float amount, std::uint32_t oversampling, std::uint32_t channelCount) : curve(shape.begin(), shape.end()), drive(2.0F * std::clamp(amount, 0.0F, 0.999F) / (1.0F - std::clamp(amount, 0.0F, 0.999F))), factor(oversampling), channels(channelCount) {
    if (factor > 1) {
        filter = makeFilter(factor);
        inputs.assign(channels, std::vector<float>(kTaps, 0.0F));
        bents.assign(channels, std::vector<float>(filter.size(), 0.0F));
    }
}

// A sinc that passes what the sound holds, under the window of Blackman, whose samples sum to 1.
std::vector<float> Waveshaper::makeFilter(std::uint32_t factor) {
    const std::size_t length = kTaps * factor;
    const double cutoff = 0.45 / factor;
    const double middle = static_cast<double>(length - 1) / 2.0;
    std::vector<float> made(length);
    double sum = 0.0;
    for (std::size_t tap = 0; tap < length; ++tap) {
        const double offset = static_cast<double>(tap) - middle;
        const double angle = 2.0 * std::numbers::pi * cutoff * offset;
        const double turn = 2.0 * std::numbers::pi * static_cast<double>(tap) / static_cast<double>(length - 1);
        const double window = 0.42 - 0.5 * std::cos(turn) + 0.08 * std::cos(2.0 * turn);
        const double value = std::sin(angle) / angle * window;
        made[tap] = static_cast<float>(value);
        sum += value;
    }

    for (float& tap : made) {
        tap = static_cast<float>(tap / sum);
    }

    return made;
}

void Waveshaper::process(std::span<float> samples) {
    if (factor == 1) {
        std::ranges::transform(samples, samples.begin(), [this](float sample) { return bend(sample); });
        return;
    }

    for (std::uint32_t channel = 0; channel < channels; ++channel) {
        bendOversampled(samples, channel);
    }
}

// A curve spans the samples from -1 to 1, with a line between two of its points, and holds its ends past them.
float Waveshaper::bend(float sample) const noexcept {
    if (curve.empty()) {
        return (1.0F + drive) * sample / (1.0F + drive * std::abs(sample));
    }

    const auto last = static_cast<float>(curve.size() - 1);
    const float place = std::clamp((sample + 1.0F) * 0.5F * last, 0.0F, last);
    const auto point = static_cast<std::size_t>(place);
    const std::size_t next = std::min(point + 1, curve.size() - 1);
    return std::lerp(curve[point], curve[next], place - static_cast<float>(point));
}

// Each faster sample reads the taps of the filter of its phase, and each sample of the sound the whole filter over the bent ones.
void Waveshaper::bendOversampled(std::span<float> samples, std::uint32_t channel) {
    const std::size_t frames = samples.size() / channels;
    input = inputs[channel];
    for (std::size_t frame = 0; frame < frames; ++frame) {
        input.push_back(samples[frame * channels + channel]);
    }

    bent = bents[channel];
    const std::size_t history = bent.size();
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const std::size_t newest = kTaps + frame;
        for (std::size_t phase = 0; phase < factor; ++phase) {
            float sum = 0.0F;
            for (std::size_t tap = 0; tap < kTaps; ++tap) {
                sum += filter[tap * factor + phase] * input[newest - tap];
            }

            bent.push_back(bend(sum * static_cast<float>(factor)));
        }
    }

    for (std::size_t frame = 0; frame < frames; ++frame) {
        const std::size_t newest = history + (frame + 1) * factor - 1;
        float sum = 0.0F;
        for (std::size_t tap = 0; tap < filter.size(); ++tap) {
            sum += filter[tap] * bent[newest - tap];
        }

        samples[frame * channels + channel] = sum;
    }

    std::copy_n(input.end() - static_cast<std::ptrdiff_t>(kTaps), kTaps, inputs[channel].begin());
    std::copy_n(bent.end() - static_cast<std::ptrdiff_t>(history), history, bents[channel].begin());
}

} // namespace haylen::audio
