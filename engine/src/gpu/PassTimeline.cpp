#include "gpu/PassTimeline.hpp"

#include <algorithm>
#include <cstddef>

namespace haylen::gpu {

std::optional<double> PassTimeline::addFrame(std::uint64_t frame, std::span<const std::uint64_t> times, std::span<double> passes) noexcept {
    std::uint64_t ended = 0;
    for (std::size_t pass = 0; pass < times.size() / 2U; ++pass) {
        ended = std::max(ended, times[pass * 2U + 1U]);
    }

    const bool follows = lastFrame && *lastFrame + 1U == frame && ended >= lastEnd;
    std::uint64_t reached = follows ? lastEnd : 0U;
    std::uint64_t busy = 0;
    bool written = true;
    for (std::size_t pass = 0; pass < times.size() / 2U; ++pass) {
        const std::uint64_t begin = times[pass * 2U];
        const std::uint64_t end = times[pass * 2U + 1U];
        written = written && begin != 0 && end >= begin;

        const std::uint64_t start = std::max(begin, reached);
        const std::uint64_t worked = end > start ? end - start : 0U;
        busy += worked;
        reached = std::max(reached, end);
        if (!passes.empty()) {
            passes[pass] = static_cast<double>(worked) * 1e-9;
        }
    }

    // The end of a frame with timestamps that cannot be trusted bounds nothing, so the frame after it counts its first pass whole.
    lastFrame = written ? std::optional(frame) : std::nullopt;
    lastEnd = reached;

    if (!written) {
        return std::nullopt;
    }

    return static_cast<double>(busy) * 1e-9;
}

} // namespace haylen::gpu
