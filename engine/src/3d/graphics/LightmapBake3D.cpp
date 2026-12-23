#include "haylen/3d/graphics/LightmapBake3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void LightmapBake3D::check() const {
    if (width < 1 || height < 1 || width > kMaxSide || height > kMaxSide) {
        throw std::invalid_argument(std::format("The width and the height of a lightmap must be whole numbers from 1 to {} texels, but they are {} and {}.", kMaxSide, width, height));
    }

    if (samples < 1 || samples > kMaxSamples) {
        throw std::invalid_argument(std::format("The samples of a lightmap must be a whole number from 1 to {}.", kMaxSamples));
    }

    if (bounces < 0 || bounces > kMaxBounces) {
        throw std::invalid_argument(std::format("The bounces of a lightmap must be a whole number from 0 to {}.", kMaxBounces));
    }

    if (!(std::isfinite(frameTime) && frameTime > 0.0F)) {
        throw std::invalid_argument("The frame time of the bake of a lightmap must be a finite number of seconds above 0, such as 0.033.");
    }

    if (std::ranges::any_of(baked, [this](LightInstance3D light) { return std::ranges::find(realTime, light) != realTime.end(); })) {
        throw std::invalid_argument("A light is either baked into a lightmap or stays in real time, but one stands in both lists of the bake.");
    }
}

} // namespace haylen::graphics3d
