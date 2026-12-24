#include "haylen/audio/Analyzer.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <numbers>
#include <stdexcept>

#include "audio/Fft.hpp"
#include "haylen/core/TypeBuilder.hpp"

namespace haylen::audio {

Analyzer::Analyzer(const Settings& settings) : size(settings.size), smoothing(settings.smoothing), minDecibels(settings.minDecibels), maxDecibels(settings.maxDecibels) {
    requireSize(settings.size);
    requireSmoothing(settings.smoothing);
    requireRange(settings.minDecibels, settings.maxDecibels);

    for (Snapshot& snapshot : snapshots) {
        snapshot.magnitudes.assign(getBins(), 0.0F);
        snapshot.waveform.assign(size, 0.0F);
    }

    history.assign(size, 0.0F);
    smoothed.assign(getBins(), 0.0F);
    spectrum.assign(size, {});
    transform = std::make_unique<Fft>(size);

    // The Blackman window keeps the energy of a tone in a few bins around its frequency.
    window.resize(size);
    for (std::uint32_t index = 0; index < size; ++index) {
        const double phase = 2.0 * std::numbers::pi * static_cast<double>(index) / static_cast<double>(size);
        window[index] = static_cast<float>(0.42 - 0.5 * std::cos(phase) + 0.08 * std::cos(2.0 * phase));
    }
}

Analyzer::~Analyzer() = default;

void Analyzer::describe(core::TypeBuilder<Analyzer>& type) {
    type.name("Analyzer").base<Effect>();
    type.property<&Analyzer::getSize>("size");
    type.property<&Analyzer::getSmoothing, &Analyzer::setSmoothing>("smoothing", {.flags = {.animate = true}});
    type.property<&Analyzer::getMinDecibels, &Analyzer::setMinDecibels>("minDecibels", {.flags = {.animate = true}});
    type.property<&Analyzer::getMaxDecibels, &Analyzer::setMaxDecibels>("maxDecibels", {.flags = {.animate = true}});
    type.property<&Analyzer::getBins>("bins");
    type.property<&Analyzer::getSampleRate>("sampleRate");
    type.property<&Analyzer::getBinWidth>("binWidth");
}

float Analyzer::getBinWidth() const noexcept {
    return static_cast<float>(sampleRate) / static_cast<float>(size);
}

void Analyzer::setSmoothing(float value) {
    requireSmoothing(value);
    smoothing.store(value, std::memory_order_relaxed);
}

void Analyzer::setMinDecibels(float value) {
    requireRange(value, maxDecibels);
    minDecibels = value;
}

void Analyzer::setMaxDecibels(float value) {
    requireRange(minDecibels, value);
    maxDecibels = value;
}

void Analyzer::requireSize(std::uint32_t value) {
    if (value < kMinSize || value > kMaxSize || !std::has_single_bit(value)) {
        throw std::invalid_argument("The size of an audio analyzer must be a power of two from 32 to 32768.");
    }
}

void Analyzer::requireSmoothing(float value) {
    if (!(value >= 0.0F && value <= 1.0F)) {
        throw std::invalid_argument("The smoothing of an audio analyzer must be from 0 to 1.");
    }
}

void Analyzer::requireRange(float minimum, float maximum) {
    if (!std::isfinite(minimum) || !std::isfinite(maximum) || minimum >= maximum) {
        throw std::invalid_argument("The minimum decibels of an audio analyzer must be below its maximum decibels, and both must be finite.");
    }
}

std::size_t Analyzer::readFrequencies(std::span<float> levels) {
    const Snapshot& newest = takeNewest();
    const std::size_t count = std::min(levels.size(), newest.magnitudes.size());
    const float range = maxDecibels - minDecibels;
    for (std::size_t bin = 0; bin < count; ++bin) {
        const float magnitude = newest.magnitudes[bin];
        const float decibels = magnitude > 0.0F ? 20.0F * std::log10(magnitude) : minDecibels;
        levels[bin] = std::clamp((decibels - minDecibels) / range, 0.0F, 1.0F);
    }

    return count;
}

std::size_t Analyzer::readWaveform(std::span<float> samples) {
    const Snapshot& newest = takeNewest();
    const std::size_t count = std::min(samples.size(), newest.waveform.size());
    std::copy_n(newest.waveform.end() - static_cast<std::ptrdiff_t>(count), count, samples.begin());
    return count;
}

const Analyzer::Snapshot& Analyzer::takeNewest() noexcept {
    if ((waiting.load(std::memory_order_acquire) & kFresh) != 0) {
        reading = static_cast<std::uint8_t>(waiting.exchange(reading, std::memory_order_acq_rel) & ~kFresh);
    }

    return snapshots[reading];
}

// Joining a bus or a voice forgets the sound of the earlier one, so the first spectrum measures only what the analyzer hears from now on.
void Analyzer::prepare(std::uint32_t rate, std::uint32_t count) {
    sampleRate = rate;
    channels = count;
    std::ranges::fill(history, 0.0F);
    std::ranges::fill(smoothed, 0.0F);
    next = 0;
    pending = 0;
    for (Snapshot& snapshot : snapshots) {
        std::ranges::fill(snapshot.magnitudes, 0.0F);
        std::ranges::fill(snapshot.waveform, 0.0F);
    }

    writing = 0;
    waiting.store(1, std::memory_order_release);
    reading = 2;
}

void Analyzer::process(const float* input, float* output, std::uint32_t frames) noexcept {
    const std::size_t samples = static_cast<std::size_t>(frames) * channels;
    if (output != input) {
        std::copy_n(input, samples, output);
    }

    const float share = 1.0F / static_cast<float>(channels);
    for (std::uint32_t frame = 0; frame < frames; ++frame) {
        const float* in = input + static_cast<std::size_t>(frame) * channels;
        float sum = 0.0F;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            sum += in[channel];
        }

        history[next] = sum * share;
        next = (next + 1) % size;
    }

    pending += frames;
    if (pending >= size / 4) {
        pending = 0;
        analyze();
    }
}

// The magnitudes scale by the size, so a tone at full scale measures the coherent gain of the window, and each one keeps the share of the earlier spectrum that the smoothing asks for before it is published.
void Analyzer::analyze() noexcept {
    Snapshot& target = snapshots[writing];
    for (std::uint32_t index = 0; index < size; ++index) {
        const float sample = history[(next + index) % size];
        target.waveform[index] = sample;
        spectrum[index] = {sample * window[index], 0.0F};
    }

    transform->forward(spectrum);

    const float keep = getSmoothing();
    const float scale = 1.0F / static_cast<float>(size);
    for (std::uint32_t bin = 0; bin < getBins(); ++bin) {
        const float magnitude = std::abs(spectrum[bin]) * scale;
        smoothed[bin] = keep * smoothed[bin] + (1.0F - keep) * magnitude;
        target.magnitudes[bin] = smoothed[bin];
    }

    writing = static_cast<std::uint8_t>(waiting.exchange(static_cast<std::uint8_t>(writing | kFresh), std::memory_order_acq_rel) & ~kFresh);
}

} // namespace haylen::audio
