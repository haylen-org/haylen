#include "haylen/3d/physics/RayBatch3D.hpp"

#include <algorithm>
#include <stdexcept>

namespace haylen::physics3d {

void RayBatch3D::requireIndex(std::size_t index) const {
    if (index >= rays.size()) {
        throw std::out_of_range("The ray batch holds no ray at that index.");
    }
}

void RayBatch3D::requireIdle() const {
    if (casting) {
        throw std::logic_error("A 3D physics world casts the ray batch now, so it takes no change until the cast ends.");
    }
}

void RayBatch3D::requireHits() const {
    if (casting) {
        throw std::logic_error("A 3D physics world casts the ray batch now, so its hits are ready once the cast ends.");
    }
}

void RayBatch3D::resize(std::size_t count) {
    requireIdle();
    if (count > kMaxRays) {
        throw std::length_error("A ray batch holds at most 1048576 rays.");
    }

    rays.resize(count, math::Ray3D{.origin = {}, .direction = math::Vec3::forward(), .length = 0.0F});
    hits.resize(count);
}

void RayBatch3D::setRay(std::size_t index, const math::Ray3D& ray) {
    requireIdle();
    requireIndex(index);
    rays[index] = ray;
}

const math::Ray3D& RayBatch3D::getRay(std::size_t index) const {
    requireIndex(index);
    return rays[index];
}

void RayBatch3D::writeRays(std::span<const float> values) {
    requireIdle();
    if (values.size() < rays.size() * kRayFloats) {
        throw std::invalid_argument("The rays of a ray batch take seven floats for each ray: the origin, the direction and the length.");
    }

    for (std::size_t index = 0; index < rays.size(); ++index) {
        const std::span<const float> source = values.subspan(index * kRayFloats, kRayFloats);
        rays[index] = {.origin = {source[0], source[1], source[2]}, .direction = {source[3], source[4], source[5]}, .length = source[6]};
    }
}

const std::optional<RaycastHit3D>& RayBatch3D::getHit(std::size_t index) const {
    requireHits();
    requireIndex(index);
    return hits[index];
}

void RayBatch3D::shift(math::Vec3 offset) noexcept {
    for (math::Ray3D& ray : rays) {
        ray.origin -= offset;
    }

    for (std::optional<RaycastHit3D>& hit : hits) {
        if (hit) {
            hit->hit.point -= offset;
        }
    }
}

void RayBatch3D::readHits(std::span<float> values) const {
    requireHits();
    if (values.size() < hits.size() * kHitFloats) {
        throw std::invalid_argument("The hits of a ray batch take eight floats for each ray: whether it hit, the distance, the point and the normal.");
    }

    for (std::size_t index = 0; index < hits.size(); ++index) {
        const std::optional<RaycastHit3D>& hit = hits[index];
        const std::span<float> target = values.subspan(index * kHitFloats, kHitFloats);
        if (!hit) {
            std::ranges::fill(target, 0.0F);
            continue;
        }

        target[0] = 1.0F;
        target[1] = hit->hit.distance;
        target[2] = hit->hit.point.x;
        target[3] = hit->hit.point.y;
        target[4] = hit->hit.point.z;
        target[5] = hit->hit.normal.x;
        target[6] = hit->hit.normal.y;
        target[7] = hit->hit.normal.z;
    }
}

} // namespace haylen::physics3d
