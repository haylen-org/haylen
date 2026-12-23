#include "haylen/3d/graphics/ShieldHits3D.hpp"

#include <cmath>
#include <stdexcept>
#include <vector>

namespace haylen::graphics3d {

void ShieldHits3D::add(Material3D& material, math::Vec3 point, float time) {
    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("hit_points") == nullptr) {
        throw std::invalid_argument("Only a material with the energy surface shader of \"graphics3d.surfaceShader\", such as the presets \"shield\" and \"hologram\", shows hits.");
    }

    if (!point.isFinite() || !std::isfinite(time) || time <= 0.0F) {
        throw std::invalid_argument("A hit needs a finite point in the space of the mesh and the time of the world in seconds, a finite number above 0.");
    }

    // Each hit takes the three numbers of its point and its time, and a place that never took one holds the time 0, so it goes first.
    std::vector<float> hits = material.get("hit_points");
    std::size_t oldest = 0;
    for (std::size_t index = 1; index < kMaxHits; ++index) {
        if (hits[index * 4 + 3] < hits[oldest * 4 + 3]) {
            oldest = index;
        }
    }

    hits[oldest * 4] = point.x;
    hits[oldest * 4 + 1] = point.y;
    hits[oldest * 4 + 2] = point.z;
    hits[oldest * 4 + 3] = time;
    material.set("hit_points", hits);
}

} // namespace haylen::graphics3d
