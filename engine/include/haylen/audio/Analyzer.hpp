#pragma once

#include <array>
#include <atomic>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/audio/Effect.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::audio {

class Fft;

// Measures the sound of the bus or the voice it joins, as an effect that lets the sound through as it is, for visualizations and effects that react to the sound: the master bus measures what the output plays. The mixer mixes every channel down to one, keeps the last `size` samples and, every quarter of them, computes their spectrum through a Blackman window, a fast Fourier transform and a smoothing over time, and the frame thread reads the newest spectrum and samples without waiting for the mixer.
class Analyzer final : public Effect {
  public:
    // The size is the count of samples of each spectrum, a power of two, whose half is the count of frequency bins. The smoothing, from 0 to 1, keeps that share of the earlier spectrum in each new one, and the levels of the bins run from 0 at the minimum to 1 at the maximum in decibels.
    struct Settings {
        std::uint32_t size = 2048;
        float smoothing = 0.8F;
        float minDecibels = -100.0F;
        float maxDecibels = -30.0F;
    };

    static constexpr std::uint32_t kMinSize = 32;
    static constexpr std::uint32_t kMaxSize = 32768;

    explicit Analyzer(const Settings& settings);
    ~Analyzer() override;

    // Describes the effect to the type registry, with its settings and the format of its spectrum as properties.
    static void describe(core::TypeBuilder<Analyzer>& type);

    [[nodiscard]] std::uint32_t getSize() const noexcept {
        return size;
    }
    [[nodiscard]] std::uint32_t getBins() const noexcept {
        return size / 2;
    }

    // The sample rate of the mixer that the analyzer joined, or 0 before it joins one.
    [[nodiscard]] std::uint32_t getSampleRate() const noexcept {
        return sampleRate;
    }

    // The width in hertz of each frequency bin, so the bin at index `i` from 0 holds the frequencies around `i` times the width, or 0 before the analyzer joins a mixer.
    [[nodiscard]] float getBinWidth() const noexcept;

    [[nodiscard]] float getSmoothing() const noexcept {
        return smoothing.load(std::memory_order_relaxed);
    }
    void setSmoothing(float value);
    [[nodiscard]] float getMinDecibels() const noexcept {
        return minDecibels;
    }
    void setMinDecibels(float value);
    [[nodiscard]] float getMaxDecibels() const noexcept {
        return maxDecibels;
    }
    void setMaxDecibels(float value);

    // Writes the level of each frequency bin of the newest spectrum, from the lowest frequency, as many as fit, and returns how many it wrote. A level runs from 0 at the minimum decibels to 1 at the maximum, and silence reads 0.
    std::size_t readFrequencies(std::span<float> levels);

    // Writes the newest samples of the sound, the oldest first and mixed down to one channel, as many as fit, and returns how many it wrote.
    std::size_t readWaveform(std::span<float> samples);

    [[nodiscard]] float getTail() const noexcept override {
        return 0.0F;
    }

  private:
    // What one analysis publishes: the smoothed magnitude of each bin and the samples it measured.
    struct Snapshot {
        std::vector<float> magnitudes;
        std::vector<float> waveform;
    };

    // The slot that waits for the reader carries this mark while it holds an analysis that the reader did not take yet.
    static constexpr std::uint8_t kFresh = 4;

    static void requireSize(std::uint32_t value);
    static void requireSmoothing(float value);
    static void requireRange(float minimum, float maximum);

    void prepare(std::uint32_t rate, std::uint32_t count) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;
    void analyze() noexcept;

    // Takes the newest analysis on the frame thread and returns the slot that the reader holds.
    const Snapshot& takeNewest() noexcept;

    const std::uint32_t size;
    std::atomic<float> smoothing;
    float minDecibels;
    float maxDecibels;
    std::uint32_t sampleRate = 0;

    // The three slots of a buffer that the mixer writes and the frame thread reads without waiting: the mixer fills its slot and swaps it with the one that waits, and the reader swaps the one it holds with the waiting one when that one is fresh.
    std::array<Snapshot, 3> snapshots;
    std::atomic<std::uint8_t> waiting{1};
    std::uint8_t writing = 0;
    std::uint8_t reading = 2;

    // Audio thread state: the channels of the mix, the ring of the last samples, the samples since the last analysis and the work of the transform.
    std::uint32_t channels = 0;
    std::vector<float> history;
    std::size_t next = 0;
    std::size_t pending = 0;
    std::vector<float> window;
    std::vector<float> smoothed;
    std::vector<std::complex<float>> spectrum;
    std::unique_ptr<Fft> transform;
};

} // namespace haylen::audio
