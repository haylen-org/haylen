#include "haylen/2d/physics/RayBatch2D.hpp"

#include <stdexcept>
#include <string>

namespace haylen::physics2d {

void RayBatch2D::requireIndex(std::size_t index) const {
    if (index >= rays.size()) {
        throw std::out_of_range("Ray " + std::to_string(index) + " is outside the batch of " + std::to_string(rays.size()) + " rays.");
    }
}

void RayBatch2D::resize(std::size_t count) {
    if (count > kMaxRays) {
        throw std::invalid_argument("A ray batch holds at most " + std::to_string(kMaxRays) + " rays.");
    }

    rays.resize(count);
    results.resize(count);
}

void RayBatch2D::setRay(std::size_t index, math::Vec2 from, math::Vec2 to) {
    requireIndex(index);
    rays[index] = {from, to};
}

const math::Segment2D& RayBatch2D::getRay(std::size_t index) const {
    requireIndex(index);
    return rays[index];
}

const std::optional<RaycastHit2D>& RayBatch2D::getHit(std::size_t index) const {
    requireIndex(index);
    return results[index];
}

} // namespace haylen::physics2d
