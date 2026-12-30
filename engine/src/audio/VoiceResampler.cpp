#include "audio/VoiceResampler.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <numeric>

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::audio {

ma_resampling_backend_vtable VoiceResampler::vtable{&VoiceResampler::getHeapSize, &VoiceResampler::init, &VoiceResampler::uninit, &VoiceResampler::process, &VoiceResampler::setRate, nullptr, nullptr, nullptr, nullptr, &VoiceResampler::reset};

// The kernels are made here, as a mixer starts, so no voice waits for them.
ma_resampler_config VoiceResampler::configure() {
    static_cast<void>(getKernels());
    ma_resampler_config config = ma_resampler_config_init(ma_format_f32, 0, 0, 0, ma_resample_algorithm_custom);
    config.pBackendVTable = &vtable;
    return config;
}

const VoiceResampler::Kernels& VoiceResampler::getKernels() {
    static const Kernels& kernels = *new Kernels(makeKernels());
    return kernels;
}

// Every kernel lies under the same window, and each one cuts a part of an octave lower than the one before.
VoiceResampler::Kernels VoiceResampler::makeKernels() {
    Kernel windows(kPhases);
    for (std::size_t phase = 0; phase < kPhases; ++phase) {
        for (std::size_t tap = 0; tap < kTaps; ++tap) {
            windows[phase][tap] = static_cast<float>(getWindow(getDistance(phase, tap) / static_cast<double>(kLookahead)));
        }
    }

    Kernels kernels;
    for (std::size_t index = 0; index < kKernels; ++index) {
        kernels[index] = makeKernel(std::exp2(-static_cast<double>(index) / static_cast<double>(kKernelsPerOctave)), windows);
    }

    return kernels;
}

// Each phase holds the weights of the frames around a place between two of them, whose sum is one, so the level of a sound stays the same at every phase.
VoiceResampler::Kernel VoiceResampler::makeKernel(double cutoff, const Kernel& windows) {
    Kernel kernel(kPhases);
    for (std::size_t phase = 0; phase < kPhases; ++phase) {
        std::array<double, kTaps> weights{};
        for (std::size_t tap = 0; tap < kTaps; ++tap) {
            const double angle = std::numbers::pi * cutoff * getDistance(phase, tap);
            const double sinc = angle == 0.0 ? 1.0 : std::sin(angle) / angle;
            weights[tap] = sinc * static_cast<double>(windows[phase][tap]);
        }

        const double sum = std::accumulate(weights.begin(), weights.end(), 0.0);
        std::ranges::transform(weights, kernel[phase].begin(), [sum](double weight) { return static_cast<float>(weight / sum); });
    }

    return kernel;
}

// How far a frame of the window lies from the place that a phase stands for, in frames.
double VoiceResampler::getDistance(std::size_t phase, std::size_t tap) noexcept {
    return static_cast<double>(tap) - static_cast<double>(kLookahead - 1) - static_cast<double>(phase) / static_cast<double>(kPhases);
}

double VoiceResampler::getWindow(double place) noexcept {
    return getBessel(kWindowShape * std::sqrt(std::max(0.0, 1.0 - place * place))) / getBessel(kWindowShape);
}

// The modified Bessel function of the first kind and order zero, by its series, whose terms fall under the precision of a double well before the last one.
double VoiceResampler::getBessel(double value) noexcept {
    double term = 1.0;
    double sum = 1.0;
    for (int index = 1; index < 32; ++index) {
        const double factor = value / (2.0 * static_cast<double>(index));
        term *= factor * factor;
        sum += term;
    }

    return sum;
}

ma_result VoiceResampler::getHeapSize(void*, const ma_resampler_config*, std::size_t* size) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        *size = 0;
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result VoiceResampler::init(void*, const ma_resampler_config* config, void*, ma_resampling_backend** backend) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, MA_ERROR, [&]() -> ma_result {
        auto made = std::unique_ptr<VoiceResampler>(new VoiceResampler(config->channels));
        made->setStep(config->sampleRateIn, config->sampleRateOut);
        *backend = made.release();
        return MA_SUCCESS;
    });
    // clang-format on
}

void VoiceResampler::uninit(void*, ma_resampling_backend* backend, const ma_allocation_callbacks*) {
    platform::BoundaryGuard::run(__func__, [&] { std::unique_ptr<VoiceResampler>(static_cast<VoiceResampler*>(backend)).reset(); });
}

ma_result VoiceResampler::setRate(void*, ma_resampling_backend* backend, ma_uint32 rateIn, ma_uint32 rateOut) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        static_cast<VoiceResampler*>(backend)->setStep(rateIn, rateOut);
        return MA_SUCCESS;
    });
    // clang-format on
}

ma_result VoiceResampler::reset(void*, ma_resampling_backend* backend) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<VoiceResampler*>(backend);
        std::ranges::fill(self.lines, 0.0F);
        self.place = (std::uint64_t{kLookahead} + 1) * kOneFrame;
        return MA_SUCCESS;
    });
    // clang-format on
}

// A pitch that reads faster than the mix plays folds what lies above half of the rate of the mix back into the sound, so its kernel cuts lower.
void VoiceResampler::setStep(std::uint32_t rateIn, std::uint32_t rateOut) noexcept {
    step = std::uint64_t{rateIn} * kOneFrame / rateOut;
    const double octaves = std::log2(static_cast<double>(rateIn) / static_cast<double>(rateOut));
    const auto index = static_cast<std::size_t>(std::clamp(octaves * static_cast<double>(kKernelsPerOctave), 0.0, static_cast<double>(kKernels - 1)));
    kernel = &getKernels()[index];
}

// A round reads only the frames that the frames it gives need, since the voice loses what a resampler still holds as its sound ends.
ma_result VoiceResampler::process(void*, ma_resampling_backend* backend, const void* framesIn, ma_uint64* frameCountIn, void* framesOut, ma_uint64* frameCountOut) {
    // clang-format off
    return platform::BoundaryGuard::runRealtime(__func__, MA_ERROR, [&]() -> ma_result {
        auto& self = *static_cast<VoiceResampler*>(backend);
        const auto* input = static_cast<const float*>(framesIn);
        auto* output = static_cast<float*>(framesOut);
        ma_uint64 read = 0;
        ma_uint64 written = 0;
        while (written < *frameCountOut) {
            const ma_uint64 needed = (self.place + self.step * (*frameCountOut - written - 1)) / kOneFrame;
            const ma_uint64 taken = std::min({needed, *frameCountIn - read, ma_uint64{kRoundFrames}});
            self.take(input + read * self.channels, static_cast<std::size_t>(taken));
            read += taken;

            const ma_uint64 ready = self.place / kOneFrame;
            if (self.step == kOneFrame && self.place % kOneFrame < kOnePhase && ready <= taken) {
                written += self.copy(output + written * self.channels, std::min<ma_uint64>(*frameCountOut - written, taken + 1 - ready));
            }

            for (; written < *frameCountOut && self.place / kOneFrame <= taken; ++written) {
                self.write(output + written * self.channels);
                self.place += self.step;
            }

            self.settle(static_cast<std::size_t>(taken));
            if (taken < needed && read == *frameCountIn) {
                break;
            }
        }

        *frameCountIn = read;
        *frameCountOut = written;
        return MA_SUCCESS;
    });
    // clang-format on
}

// Each channel lies in a line of its own, its last frames before the new ones.
void VoiceResampler::take(const float* frames, std::size_t count) noexcept {
    for (std::uint32_t channel = 0; channel < channels; ++channel) {
        float* const line = lines.data() + channel * kLineFrames + kTaps;
        for (std::size_t frame = 0; frame < count; ++frame) {
            line[frame] = frames[frame * channels + channel];
        }
    }
}

void VoiceResampler::settle(std::size_t count) noexcept {
    if (count == 0) {
        return;
    }

    place -= count * kOneFrame;
    for (std::uint32_t channel = 0; channel < channels; ++channel) {
        const auto line = lines.begin() + static_cast<std::ptrdiff_t>(channel * kLineFrames);
        std::copy_n(line + static_cast<std::ptrdiff_t>(count), kTaps, line);
    }
}

// A voice at the rate of the mix gives its frames as they are.
ma_uint64 VoiceResampler::copy(float* frames, ma_uint64 count) noexcept {
    const std::size_t first = static_cast<std::size_t>(place / kOneFrame) + kLookahead - 1;
    for (std::uint32_t channel = 0; channel < channels; ++channel) {
        const float* const line = lines.data() + channel * kLineFrames + first;
        for (std::size_t frame = 0; frame < count; ++frame) {
            frames[frame * channels + channel] = line[frame];
        }
    }

    place += count * kOneFrame;
    return count;
}

// The sums of four lanes add up apart, so the compiler reads four samples at once and every platform adds them in one order.
void VoiceResampler::write(float* frame) const noexcept {
    const auto first = static_cast<std::size_t>(place / kOneFrame);
    const std::array<float, kTaps>& weights = (*kernel)[static_cast<std::size_t>(place % kOneFrame / kOnePhase)];
    for (std::uint32_t channel = 0; channel < channels; ++channel) {
        const float* const window = lines.data() + channel * kLineFrames + first;
        std::array<float, kLanes> sums{};
        for (std::size_t tap = 0; tap < kTaps; tap += kLanes) {
            for (std::size_t lane = 0; lane < kLanes; ++lane) {
                sums[lane] += window[tap + lane] * weights[tap + lane];
            }
        }

        frame[channel] = (sums[0] + sums[1]) + (sums[2] + sums[3]);
    }
}

} // namespace haylen::audio
