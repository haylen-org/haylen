#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/SplatKeys3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The sort of the splats of a cloud on the CPU by the keys of `SplatKeys3D`, for the devices without compute programs: the keys run on the task pool in parallel and a counting sort orders them in one pass, so an order of a million splats takes a few milliseconds. The storage of one order serves the next, so an order of as many splats allocates nothing.
class SplatOrder3D final {
  public:
    // Writes the places of the splats that the view sees into the first places of `order`, the farthest first, and those of equal keys in their order, writes -1 into the other places, and returns how many splats the view sees. Throws `std::invalid_argument` when the order holds fewer places than there are splats.
    [[nodiscard]] std::size_t sort(core::JobSystem& jobs, std::span<const math::Vec4> centers, const SplatKeys3D& keys, std::span<float> order);

  private:
    static constexpr std::size_t kGrain = 4096;

    std::vector<std::uint16_t> measured;
    std::vector<std::uint32_t> starts;
};

} // namespace haylen::graphics3d
