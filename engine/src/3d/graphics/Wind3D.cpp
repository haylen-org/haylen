#include "haylen/3d/graphics/Wind3D.hpp"

#include <cmath>
#include <stdexcept>

namespace haylen::graphics3d {

void Wind3D::writeTo(Material3D& material) const {
    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("wind_direction") == nullptr || shader.findUniform("wind_settings") == nullptr || shader.findUniform("wind_benders") == nullptr) {
        throw std::invalid_argument("Only a material with the foliage surface shader of \"graphics3d.surfaceShader\" takes a wind.");
    }

    const bool finite = std::isfinite(direction.x) && std::isfinite(direction.y) && std::isfinite(direction.z) && std::isfinite(strength) && std::isfinite(frequency) && std::isfinite(gustLength) && std::isfinite(flutter) && std::isfinite(bendHeight);
    if (!finite || strength < 0.0F || frequency < 0.0F || flutter < 0.0F || flutter > 1.0F || gustLength <= 0.0F || bendHeight <= 0.0F) {
        throw std::invalid_argument("A wind needs finite numbers, a strength and a frequency of 0 or more, a flutter from 0 to 1 and a gust length and a bend height above 0.");
    }

    // The direction lies on the ground, so the wind never lifts the stems, and a wind without a direction holds them still.
    const math::Vec3 ground{direction.x, 0.0F, direction.z};
    const float length = ground.getLength();
    const math::Vec3 along = length > 0.0F ? ground / length : math::Vec3{};
    material.set("wind_direction", std::array<float, 4>{along.x, along.y, along.z, strength});
    material.set("wind_settings", std::array<float, 4>{frequency, gustLength, flutter, bendHeight});

    std::array<float, kMaxBenders * 4> spheres{};
    for (std::size_t index = 0; index < kMaxBenders; ++index) {
        const Bender& bender = benders[index];
        if (!std::isfinite(bender.center.x) || !std::isfinite(bender.center.y) || !std::isfinite(bender.center.z) || !std::isfinite(bender.radius) || bender.radius < 0.0F) {
            throw std::invalid_argument("A bender of a wind needs a finite center and a radius of 0 or more.");
        }

        spheres[index * 4] = bender.center.x;
        spheres[index * 4 + 1] = bender.center.y;
        spheres[index * 4 + 2] = bender.center.z;
        spheres[index * 4 + 3] = bender.radius;
    }

    material.set("wind_benders", spheres);
}

} // namespace haylen::graphics3d
