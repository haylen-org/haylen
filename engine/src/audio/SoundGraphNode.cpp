#include "audio/SoundGraphNode.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace haylen::audio {

SoundGraphNode::SoundGraphNode(const SoundGraph::Node& value, std::uint32_t streamRate, std::uint32_t channelCount) : node(value), rate(streamRate), channels(channelCount) {
    if (const std::optional<FilterEffect::Kind> kind = findFilter(node.kind)) {
        filter = std::make_unique<FilterEffect>(*kind, FilterEffect::Settings{});
        Effect& effect = *filter;
        effect.prepare(rate, channels);
    } else if (node.kind == SoundGraph::Kind::Delay) {
        delay = std::make_unique<Delay>(Delay::Settings{.time = 0.0F, .maxTime = std::clamp(node.maxDelayTime, 0.001F, kLongestDelay), .feedback = 0.0F, .wet = 1.0F, .dry = 0.0F});
        Effect& effect = *delay;
        effect.prepare(rate, channels);
    } else if (node.kind == SoundGraph::Kind::Waveshaper && (!node.curve.empty() || node.amount > 0.0F)) {
        shaper.emplace(node.curve, node.amount, node.oversample, channels);
    }
}

std::optional<FilterEffect::Kind> SoundGraphNode::findFilter(SoundGraph::Kind kind) noexcept {
    switch (kind) {
    case SoundGraph::Kind::Lowpass:
        return FilterEffect::Kind::Lowpass;
    case SoundGraph::Kind::Highpass:
        return FilterEffect::Kind::Highpass;
    case SoundGraph::Kind::Bandpass:
        return FilterEffect::Kind::Bandpass;
    case SoundGraph::Kind::LowShelf:
        return FilterEffect::Kind::LowShelf;
    case SoundGraph::Kind::HighShelf:
        return FilterEffect::Kind::HighShelf;
    case SoundGraph::Kind::Peak:
        return FilterEffect::Kind::Peak;
    case SoundGraph::Kind::Notch:
        return FilterEffect::Kind::Notch;
    case SoundGraph::Kind::Allpass:
        return FilterEffect::Kind::Allpass;
    default:
        return std::nullopt;
    }
}

double SoundGraphNode::getTail() const noexcept {
    if (delay) {
        return delay->getMaxTime();
    }

    return filter || shaper ? kRing : 0.0;
}

void SoundGraphNode::process(const SoundGraphState::Parameters& parameters, std::span<float> samples) {
    if (node.kind == SoundGraph::Kind::Oscillator) {
        oscillate(parameters, samples);
        return;
    }

    if (parameters.bypass) {
        return;
    }

    if (node.kind == SoundGraph::Kind::Gain) {
        scaleBlock(parameters.gain, samples);
    } else if (filter) {
        filterBlock(parameters, samples);
    } else if (delay) {
        delayBlock(parameters, samples);
    } else if (shaper) {
        shaper->process(samples);
    }
}

void SoundGraphNode::filterBlock(const SoundGraphState::Parameters& parameters, std::span<float> samples) {
    const float cutoff = std::max(parameters.frequency, kLowestCutoff);
    if (cutoff != filter->getCutoff()) {
        filter->setCutoff(cutoff);
    }

    const float quality = filter->getKind() == FilterEffect::Kind::LowShelf || filter->getKind() == FilterEffect::Kind::HighShelf ? FilterEffect::Settings{}.q : std::max(parameters.qualityFactor, kLowestQuality);
    if (quality != filter->getQ()) {
        filter->setQ(quality);
    }

    const float decibels = std::clamp(parameters.gain, -FilterEffect::kMaxGain, FilterEffect::kMaxGain);
    if (filter->hasGain() && decibels != filter->getGain()) {
        filter->setGain(decibels);
    }

    Effect& effect = *filter;
    effect.process(samples.data(), samples.data(), static_cast<std::uint32_t>(samples.size() / channels));
}

// The ring takes the input of a delay of no time too, so a delay that grows from there has what came before.
void SoundGraphNode::delayBlock(const SoundGraphState::Parameters& parameters, std::span<float> samples) {
    const float time = std::clamp(parameters.delayTime, 0.0F, delay->getMaxTime());
    delay->setTime(time);
    input.assign(samples.begin(), samples.end());
    Effect& effect = *delay;
    effect.process(input.data(), samples.data(), static_cast<std::uint32_t>(samples.size() / channels));
    if (time == 0.0F) {
        std::ranges::copy(input, samples.begin());
    }
}

// A gain without a duration moves over one block, so a jump never clicks.
void SoundGraphNode::scaleBlock(float target, std::span<float> samples) {
    const std::size_t frames = samples.size() / channels;
    if (!gain) {
        gain = target;
        gainTarget = target;
    }

    if (target != gainTarget) {
        const float span = std::max(node.duration * static_cast<float>(rate), static_cast<float>(frames));
        gainTarget = target;
        gainStep = (target - *gain) / span;
    }

    float current = *gain;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        if (current != gainTarget) {
            current = std::abs(gainTarget - current) <= std::abs(gainStep) ? gainTarget : current + gainStep;
        }

        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            samples[frame * channels + channel] *= current;
        }
    }

    gain = current;
}

void SoundGraphNode::oscillate(const SoundGraphState::Parameters& parameters, std::span<float> samples) {
    const double frequency = static_cast<double>(parameters.frequency) * std::exp2(static_cast<double>(parameters.detune) / 1200.0);
    const double step = std::clamp(frequency / rate, 0.0, 0.5);
    for (float& sample : samples) {
        sample = getWave(step);
        phase += step;
        phase -= std::floor(phase);
    }
}

// Every wave but the square starts at 0 and rises, as the oscillators of browsers do.
float SoundGraphNode::getWave(double step) const noexcept {
    switch (node.waveform) {
    case SoundGraph::Waveform::Square: {
        const double width = std::clamp(static_cast<double>(node.pulseWidth), 0.0, 1.0);
        const double fall = phase - width + (phase < width ? 1.0 : 0.0);
        const float level = phase < width ? 1.0F : -1.0F;
        return level + smoothJump(phase, step) - smoothJump(fall, step);
    }
    case SoundGraph::Waveform::Sawtooth: {
        const double place = phase < 0.5 ? phase + 0.5 : phase - 0.5;
        return static_cast<float>(2.0 * place - 1.0) - smoothJump(place, step);
    }
    case SoundGraph::Waveform::Triangle: {
        const double place = phase < 0.75 ? phase + 0.25 : phase - 0.75;
        return static_cast<float>(1.0 - 4.0 * std::abs(place - 0.5));
    }
    case SoundGraph::Waveform::Sine:
    case SoundGraph::Waveform::Custom:
        break;
    }

    return static_cast<float>(std::sin(2.0 * std::numbers::pi * phase));
}

float SoundGraphNode::smoothJump(double place, double step) noexcept {
    if (step <= 0.0) {
        return 0.0F;
    }

    if (place < step) {
        const double after = place / step;
        return static_cast<float>(2.0 * after - after * after - 1.0);
    }

    if (place > 1.0 - step) {
        const double before = (place - 1.0) / step;
        return static_cast<float>(before * before + 2.0 * before + 1.0);
    }

    return 0.0F;
}

} // namespace haylen::audio
