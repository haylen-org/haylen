#include "3d/graphics/SplatOrder3D.hpp"

#include <algorithm>
#include <stdexcept>

namespace haylen::graphics3d {

std::size_t SplatOrder3D::sort(core::JobSystem& jobs, std::span<const math::Vec4> centers, const SplatKeys3D& keys, std::span<float> order) {
    const std::size_t count = centers.size();
    if (order.size() < count) {
        throw std::invalid_argument("An order of splats takes a place for each splat.");
    }

    measured.resize(count);
    // clang-format off
    jobs.parallelFor(0, count, kGrain, [this, centers, &keys](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            measured[index] = keys.measure(centers[index]);
        }
    });
    // clang-format on

    starts.assign(std::size_t{SplatKeys3D::kHidden} + 1, 0);
    for (const std::uint16_t key : measured) {
        ++starts[key];
    }

    std::uint32_t first = 0;
    for (std::uint32_t& start : starts) {
        const std::uint32_t splats = start;
        start = first;
        first += splats;
    }

    const std::size_t seen = starts[SplatKeys3D::kHidden];
    for (std::size_t index = 0; index < count; ++index) {
        if (measured[index] != SplatKeys3D::kHidden) {
            order[starts[measured[index]]++] = static_cast<float>(index);
        }
    }

    std::ranges::fill(order.subspan(seen), -1.0F);
    return seen;
}

} // namespace haylen::graphics3d
