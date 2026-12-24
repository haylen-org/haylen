#include "haylen/platform/AudioStream.hpp"

#include <algorithm>
#include <stdexcept>

#include "audio/SampleRules.hpp"

namespace haylen::platform {

AudioStream::AudioStream(std::uint32_t rate, std::uint32_t count, Format value, std::size_t frames) : sampleRate(rate), channels(count), format(value), capacity(frames), history(frames * count * 2) {
    if (sampleRate == 0 || channels == 0 || capacity == 0) {
        throw std::invalid_argument("An audio stream needs a sample rate, channels and room for at least one frame.");
    }

    ring.resize(capacity * channels);
}

std::size_t AudioStream::push(std::span<const float> samples) {
    if (format != Format::Float32) {
        throw std::logic_error("This audio stream takes 16-bit samples.");
    }

    if (!audio::SampleRules::isFinite(samples)) {
        throw std::invalid_argument("The samples of an audio stream must be finite numbers, so the stream takes none of these.");
    }

    return write(samples);
}

std::size_t AudioStream::push(std::span<const std::int16_t> samples) {
    if (format != Format::Int16) {
        throw std::logic_error("This audio stream takes float samples.");
    }

    return write(samples);
}

template <typename Sample> std::size_t AudioStream::write(std::span<const Sample> samples) {
    if (samples.size() % channels != 0) {
        throw std::invalid_argument("Audio samples come in whole frames, one sample for every channel.");
    }

    const std::size_t head = written.load(std::memory_order_relaxed);
    const std::size_t tail = consumed.load(std::memory_order_acquire);
    const std::size_t frames = std::min(samples.size() / channels, capacity - (head - tail));
    for (std::size_t frame = 0; frame < frames; ++frame) {
        float* slot = ring.data() + ((head + frame) % capacity) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            slot[channel] = toFloat(samples[frame * channels + channel]);
        }
    }

    written.store(head + frames, std::memory_order_release);
    started.store(true, std::memory_order_relaxed);

    remember(samples);
    return frames;
}

// The history takes every frame, also those that a full ring dropped, so a level meter follows a stream that no voice plays.
template <typename Sample> void AudioStream::remember(std::span<const Sample> samples) noexcept {
    const std::size_t room = history.size() / channels;
    const std::size_t frames = samples.size() / channels;
    const std::uint64_t first = pushed.load(std::memory_order_relaxed);
    begun.store(first + frames, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);

    for (std::size_t frame = frames - std::min(frames, room); frame < frames; ++frame) {
        const std::size_t offset = static_cast<std::size_t>((first + frame) % room) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            history[offset + channel].store(toFloat(samples[frame * channels + channel]), std::memory_order_relaxed);
        }
    }

    pushed.store(first + frames, std::memory_order_release);
}

float AudioStream::toFloat(float sample) noexcept {
    return sample;
}

float AudioStream::toFloat(std::int16_t sample) noexcept {
    return static_cast<float>(sample) / 32768.0F;
}

std::uint64_t AudioStream::claim() noexcept {
    return reader.fetch_add(1, std::memory_order_acq_rel) + 1;
}

void AudioStream::read(std::uint64_t token, std::span<float> output) noexcept {
    if (reader.load(std::memory_order_acquire) != token) {
        std::ranges::fill(output, 0.0F);
        return;
    }

    const std::size_t wanted = output.size() / channels;
    const std::size_t tail = consumed.load(std::memory_order_relaxed);
    const std::size_t head = written.load(std::memory_order_acquire);
    const std::size_t frames = std::min(wanted, head - tail);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        std::copy_n(ring.data() + ((tail + frame) % capacity) * channels, channels, output.data() + frame * channels);
    }

    std::fill(output.begin() + static_cast<std::ptrdiff_t>(frames * channels), output.end(), 0.0F);
    consumed.store(tail + frames, std::memory_order_release);

    if (frames < wanted && started.load(std::memory_order_relaxed)) {
        underruns.fetch_add(1, std::memory_order_relaxed);
    }
}

std::size_t AudioStream::copyLatest(std::span<float> destination) const {
    const std::size_t room = history.size() / channels;
    const std::uint64_t end = pushed.load(std::memory_order_acquire);
    const auto frames = static_cast<std::size_t>(std::min<std::uint64_t>(std::min(destination.size() / channels, capacity), end));
    const std::uint64_t first = end - frames;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const std::size_t offset = static_cast<std::size_t>((first + frame) % room) * channels;
        for (std::uint32_t channel = 0; channel < channels; ++channel) {
            destination[frame * channels + channel] = history[offset + channel].load(std::memory_order_relaxed);
        }
    }

    // A push that ran meanwhile replaced the oldest frames first, so what it left is still the newest part of the copy.
    std::atomic_thread_fence(std::memory_order_acquire);
    const std::uint64_t announced = begun.load(std::memory_order_relaxed);
    const std::uint64_t oldest = announced > room ? announced - room : 0;
    const auto lost = static_cast<std::size_t>(std::min<std::uint64_t>(oldest > first ? oldest - first : 0, frames));
    if (lost > 0) {
        std::copy(destination.begin() + static_cast<std::ptrdiff_t>(lost * channels), destination.begin() + static_cast<std::ptrdiff_t>(frames * channels), destination.begin());
    }

    return (frames - lost) * channels;
}

// The reader only moves `consumed` forward and never past `written`, so reading `consumed` first never sees more frames consumed than written.
std::size_t AudioStream::getBufferedFrames() const noexcept {
    const std::size_t tail = consumed.load(std::memory_order_acquire);
    return written.load(std::memory_order_acquire) - tail;
}

} // namespace haylen::platform
