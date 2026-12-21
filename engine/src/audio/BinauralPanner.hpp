#pragma once

#include <array>
#include <atomic>
#include <complex>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "audio/Fft.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/HrtfSet.hpp"

namespace haylen::audio {

// Places a voice around the head of a listener on headphones. It mixes the voice down to one channel and plays it through the responses of the ears for its direction, by a convolution that splits the responses into blocks and computes them with fast Fourier transforms, then delays and scales each ear. When the frame thread places the voice somewhere else, the next block plays through both the old and the new responses and fades from one to the other while the delays and the gains of the ears glide, so a voice that moves never clicks. A voice beyond the binaural voices plays through the same panner as a plain balance of the ears, and the panner fades between the two the same way.
class BinauralPanner final : public Effect {
  public:
    // The frames of each block of the convolution, which is also the latency that the panner adds.
    static constexpr std::size_t kBlock = 64;

    explicit BinauralPanner(std::shared_ptr<const HrtfSet> value);

    // Plays the voice from the direction with the gain of each ear, on the frame thread. A call that changes nothing does nothing.
    void place(float azimuth, float elevation, float left, float right);

    // Plays the voice without the responses, each ear at its gain, on the frame thread.
    void balance(float left, float right);

    [[nodiscard]] const std::shared_ptr<const HrtfSet>& getSet() const noexcept {
        return set;
    }

    [[nodiscard]] float getTail() const noexcept override {
        return tail;
    }

  private:
    // What the frame thread asked for last.
    struct Placement {
        float azimuth = 0.0F;
        float elevation = 0.0F;
        float left = 0.0F;
        float right = 0.0F;
        bool binaural = false;

        friend bool operator==(const Placement&, const Placement&) = default;
    };

    // The spectra of the blocks of the responses of both ears with the delay and the gain of each ear, one of the slots that the frame thread fills and the audio thread plays.
    struct Filter {
        std::vector<std::complex<float>> left;
        std::vector<std::complex<float>> right;
        float leftDelay = 0.0F;
        float rightDelay = 0.0F;
        float leftGain = 0.0F;
        float rightGain = 0.0F;
    };

    // The slot that waits for the audio thread carries this mark while it holds a filter that the audio thread did not take yet.
    static constexpr std::uint8_t kFresh = 8;

    // The size of each transform, a block of the input after the block before it.
    static constexpr std::size_t kSpectrum = kBlock * 2;

    void publish(Filter& filter);
    void prepare(std::uint32_t sampleRate, std::uint32_t channels) override;
    void process(const float* input, float* output, std::uint32_t frames) noexcept override;
    void convolve() noexcept;
    void accumulate(const Filter& filter, std::vector<std::complex<float>>& left, std::vector<std::complex<float>>& right) noexcept;
    [[nodiscard]] static float readLine(const std::vector<float>& line, std::size_t at, float delay) noexcept;

    const std::shared_ptr<const HrtfSet> set;
    const std::size_t partitions;
    const Fft fft{kSpectrum};

    // The four slots of filters: the frame thread writes one, one waits, the audio thread plays one and keeps the last one free, so the frame thread never writes a slot that the audio thread reads.
    std::array<Filter, 4> filters;
    std::atomic<std::uint8_t> waiting{1};
    std::uint8_t writing = 0;
    std::uint8_t playing = 2;
    std::uint8_t spare = 3;

    // Frame thread state: the last placement, the responses of its direction and the work of their transforms.
    std::optional<Placement> placed;
    std::vector<float> leftResponse;
    std::vector<float> rightResponse;
    std::vector<std::complex<float>> work;

    // Audio thread state: the channels of the mix, the block that fills and the one before it, the spectra of the last blocks of the input, the output of the last block, the delay line of each ear and the delays and gains that the ears play now.
    std::uint32_t channels = 0;
    float tail = 0.0F;
    std::vector<float> block;
    std::vector<float> previous;
    std::size_t filled = 0;
    std::vector<std::complex<float>> history;
    std::size_t newest = 0;
    std::vector<std::complex<float>> leftSum;
    std::vector<std::complex<float>> rightSum;
    std::vector<std::complex<float>> leftFading;
    std::vector<std::complex<float>> rightFading;
    std::vector<float> leftOut;
    std::vector<float> rightOut;
    std::vector<float> leftLine;
    std::vector<float> rightLine;
    std::size_t lineAt = 0;
    float leftDelay = 0.0F;
    float rightDelay = 0.0F;
    float leftGain = 0.0F;
    float rightGain = 0.0F;
};

} // namespace haylen::audio
