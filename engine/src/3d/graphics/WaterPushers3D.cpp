#include "haylen/3d/graphics/WaterPushers3D.hpp"

#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

namespace haylen::graphics3d {

void WaterPushers3D::write(Material3D& material, std::span<const Pusher> pushers) {
    if (pushers.size() > kMaxPushers) {
        throw std::invalid_argument(std::format("The water surface takes at most {} pushers, while the list holds {}.", kMaxPushers, pushers.size()));
    }

    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("water_pushers") == nullptr) {
        throw std::invalid_argument("Only a material with the water surface shader of \"graphics3d.surfaceShader\" takes pushers of the water.");
    }

    // The water lies flat, so a pusher needs its place on the plane alone, and a place without one holds the radius 0.
    std::array<float, kMaxPushers * 4> rows{};
    for (std::size_t index = 0; index < pushers.size(); ++index) {
        const Pusher& pusher = pushers[index];
        if (!pusher.center.isFinite() || !std::isfinite(pusher.radius) || !std::isfinite(pusher.depth) || pusher.radius <= 0.0F || pusher.depth < 0.0F) {
            throw std::invalid_argument("A pusher of the water needs a finite center, a radius above 0 and a depth of 0 or more.");
        }

        rows[index * 4] = pusher.center.x;
        rows[index * 4 + 1] = pusher.center.z;
        rows[index * 4 + 2] = pusher.radius;
        rows[index * 4 + 3] = pusher.depth;
    }

    material.set("water_pushers", rows);
}

} // namespace haylen::graphics3d
