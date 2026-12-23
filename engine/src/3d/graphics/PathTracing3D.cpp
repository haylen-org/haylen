#include "haylen/3d/graphics/PathTracing3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void PathTracing3D::check() const {
    if (samples < 1 || samples > kMaxSamples) {
        throw std::invalid_argument(std::format("The samples of the path tracing of a camera must be a whole number from 1 to {}.", kMaxSamples));
    }

    if (bounces < 1 || bounces > kMaxBounces) {
        throw std::invalid_argument(std::format("The bounces of the path tracing of a camera must be a whole number from 1 to {}.", kMaxBounces));
    }

    if (!(std::isfinite(frameTime) && frameTime > 0.0F)) {
        throw std::invalid_argument("The frame time of the path tracing of a camera must be a finite number of seconds above 0, such as 0.033.");
    }
}

} // namespace haylen::graphics3d
