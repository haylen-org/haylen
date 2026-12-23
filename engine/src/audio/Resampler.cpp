#include "audio/Resampler.hpp"

#include <miniaudio.h>

#include <cstddef>
#include <format>
#include <stdexcept>

namespace haylen::audio {

struct Resampler::State {
    State(const Rates& rates, std::uint32_t channelCount) {
        const ma_linear_resampler_config config = ma_linear_resampler_config_init(ma_format_f32, channelCount, rates.input, rates.output);
        if (ma_linear_resampler_init(&config, nullptr, &resampler) != MA_SUCCESS) {
            throw std::runtime_error(std::format("Sound of {} frames a second could not turn into sound of {} frames a second.", rates.input, rates.output));
        }
    }

    ~State() {
        ma_linear_resampler_uninit(&resampler, nullptr);
    }

    State(const State&) = delete;
    State& operator=(const State&) = delete;

    ma_linear_resampler resampler{};
};

Resampler::Resampler(const Rates& rates, std::uint32_t channelCount) : state(std::make_unique<State>(rates, channelCount)), channels(channelCount) {}

Resampler::~Resampler() = default;

void Resampler::append(std::span<const float> block, std::vector<float>& samples) {
    ma_uint64 inputFrames = block.size() / channels;
    ma_uint64 outputFrames = 0;
    ma_linear_resampler_get_expected_output_frame_count(&state->resampler, inputFrames, &outputFrames);

    const std::size_t start = samples.size();
    samples.resize(start + static_cast<std::size_t>(outputFrames) * channels);
    ma_linear_resampler_process_pcm_frames(&state->resampler, block.data(), &inputFrames, samples.data() + start, &outputFrames);
    samples.resize(start + static_cast<std::size_t>(outputFrames) * channels);
}

void Resampler::reset() noexcept {
    ma_linear_resampler_reset(&state->resampler);
}

} // namespace haylen::audio
