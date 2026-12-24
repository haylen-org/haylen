#pragma once

#include <algorithm>
#include <concepts>
#include <cstddef>
#include <span>

#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// Writes the places of the points of a simulation of the CPU into the numbers of an app, three for each point, as the cloths and the fluids hand them out.
class PlaceWriter3D final {
  public:
    PlaceWriter3D() = delete;

    // Writes as many places as fit, which the function tells by their number, and returns how many it wrote.
    template <std::invocable<std::size_t> FindPlace> static std::size_t write(std::span<float> values, std::size_t count, const FindPlace& findPlace) {
        const std::size_t written = std::min(count, values.size() / 3);
        for (std::size_t index = 0; index < written; ++index) {
            const math::Vec3 place = findPlace(index);
            values[index * 3] = place.x;
            values[index * 3 + 1] = place.y;
            values[index * 3 + 2] = place.z;
        }

        return written;
    }
};

} // namespace haylen::particles3d
