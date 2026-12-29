#pragma once

#include <miniaudio.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace haylen::audio {

// Turns the samples of a voice into the rate of the mix at the pitch of the voice, as the resampler of its miniaudio sound. Each frame that it gives weighs the frames around its place by a sinc under a Kaiser window, so what lies above half of the lower rate stays out of the sound, and a voice at the rate of the mix plays its samples as they are.
class VoiceResampler final {
  public:
    // The frames that a voice reads ahead of the one it plays, which a source gives as silence after its last frame, so the end of a sound comes out whole.
    static constexpr std::uint32_t kLookahead = 8;

    // Makes the sounds of an engine play through this resampler.
    [[nodiscard]] static ma_resampler_config configure();

  private:
    static constexpr std::size_t kTaps = 2 * std::size_t{kLookahead};
    static constexpr std::size_t kPhases = 512;
    static constexpr std::size_t kLanes = 4;

    // The kernels for pitches that read more than a frame for each one they give, one for each quarter of an octave up to two octaves, where the first one serves every pitch below.
    static constexpr std::size_t kKernelsPerOctave = 4;
    static constexpr std::size_t kKernels = 2 * kKernelsPerOctave + 1;
    static constexpr double kWindowShape = 6.8;

    // The most frames that a round reads, and those of a line of a channel, which keeps the last frames of the round before in front of them.
    static constexpr std::size_t kRoundFrames = 128;
    static constexpr std::size_t kLineFrames = kTaps + kRoundFrames;
    static constexpr std::uint64_t kOneFrame = std::uint64_t{1} << 32U;
    static constexpr std::uint64_t kOnePhase = kOneFrame / kPhases;

    using Kernel = std::vector<std::array<float, kTaps>>;
    using Kernels = std::array<Kernel, kKernels>;

    explicit VoiceResampler(std::uint32_t channelCount) : channels(channelCount), lines(channelCount * kLineFrames, 0.0F) {}

    [[nodiscard]] static const Kernels& getKernels();
    [[nodiscard]] static Kernels makeKernels();
    [[nodiscard]] static Kernel makeKernel(double cutoff, const Kernel& windows);
    [[nodiscard]] static double getDistance(std::size_t phase, std::size_t tap) noexcept;
    [[nodiscard]] static double getWindow(double place) noexcept;
    [[nodiscard]] static double getBessel(double value) noexcept;

    static ma_result getHeapSize(void* data, const ma_resampler_config* config, std::size_t* size);
    static ma_result init(void* data, const ma_resampler_config* config, void* heap, ma_resampling_backend** backend);
    static void uninit(void* data, ma_resampling_backend* backend, const ma_allocation_callbacks* callbacks);
    static ma_result process(void* data, ma_resampling_backend* backend, const void* framesIn, ma_uint64* frameCountIn, void* framesOut, ma_uint64* frameCountOut);
    static ma_result setRate(void* data, ma_resampling_backend* backend, ma_uint32 rateIn, ma_uint32 rateOut);
    static ma_result reset(void* data, ma_resampling_backend* backend);

    void setStep(std::uint32_t rateIn, std::uint32_t rateOut) noexcept;
    void take(const float* frames, std::size_t count) noexcept;
    void settle(std::size_t count) noexcept;
    [[nodiscard]] ma_uint64 copy(float* frames, ma_uint64 count) noexcept;
    void write(float* frame) const noexcept;

    static ma_resampling_backend_vtable vtable;

    std::uint32_t channels;
    std::vector<float> lines;

    // The place in the source, in frames with 32 bits of fraction: the whole frames still to read before the next frame comes out, and the way from one frame to the next.
    std::uint64_t place = (std::uint64_t{kLookahead} + 1) * kOneFrame;
    std::uint64_t step = kOneFrame;
    const Kernel* kernel = nullptr;
};

} // namespace haylen::audio
