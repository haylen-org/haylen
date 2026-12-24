#include "gpu/WindowSamples.hpp"

#include <algorithm>
#include <bit>
#include <utility>

#include "haylen/core/Log.hpp"
#include "haylen/gpu/ContractError.hpp"

namespace haylen::gpu {

std::uint8_t WindowSamples::getCounts(const Device::Capabilities& capabilities, Device::PixelFormat color, Device::PixelFormat depth) noexcept {
    return static_cast<std::uint8_t>(capabilities.getFormat(color).sampleCounts & capabilities.getFormat(depth).sampleCounts);
}

int WindowSamples::choose(int asked, std::uint8_t counts) {
    if (asked < 1) {
        throw ContractError(ContractError::Rule::Surface);
    }

    // Every count is a power of two, and every device draws with one sample.
    constexpr int kMostSamples = 128;
    auto samples = static_cast<int>(std::bit_floor(static_cast<unsigned>(std::min(asked, kMostSamples))));
    while (samples > 1 && (counts & static_cast<unsigned>(samples)) == 0) {
        samples /= 2;
    }

    if (samples != asked && std::exchange(lowered, asked) != asked) {
        core::Log::info("The window asks for {} samples in each pixel, and the GPU draws it with {}, the most that it has up to that count.", asked, samples);
    }

    return samples;
}

} // namespace haylen::gpu
