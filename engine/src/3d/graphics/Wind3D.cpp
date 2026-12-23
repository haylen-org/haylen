#include "haylen/3d/graphics/Wind3D.hpp"

#include <cmath>
#include <stdexcept>

#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::graphics3d {

void Wind3D::writeTo(Material3D& material) const {
    const graphics::Shader& shader = material.getOptions().shader;
    if (!shader.isValid() || shader.findUniform("wind_direction") == nullptr || shader.findUniform("wind_settings") == nullptr || shader.findUniform("wind_benders") == nullptr || shader.findUniform("wind_phase") == nullptr) {
        throw std::invalid_argument("Only a material with the foliage surface shader of \"graphics3d.surfaceShader\" takes a wind.");
    }

    const Block block = pack();
    material.set("wind_direction", block.direction);
    material.set("wind_settings", block.settings);
    material.set("wind_benders", block.benders);
    material.set("wind_phase", block.phase);
}

void Wind3D::writeTo(Renderer3D& renderer) const {
    const Block block = pack();
    renderer.setParameters(kCollection, "wind_direction", block.direction);
    renderer.setParameters(kCollection, "wind_settings", block.settings);
    renderer.setParameters(kCollection, "wind_benders", block.benders);
    renderer.setParameters(kCollection, "wind_phase", block.phase);
}

void Wind3D::shiftOrigin(const math::DVec3& offset) noexcept {
    for (Bender& bender : benders) {
        bender.center = offset.rebase(bender.center);
    }

    phase.x = turnPhase(phase.x, offset, getAlong() / gustLength, 1.0);
    phase.y = turnPhase(phase.y, offset, kLeafFlutter, static_cast<double>(math::Math::kTau));
    phase.z = turnPhase(phase.z, offset, kFurFlutter, static_cast<double>(math::Math::kTau));
}

float Wind3D::turnPhase(float phase, const math::DVec3& offset, math::Vec3 rate, double period) noexcept {
    const double turned = offset.x * static_cast<double>(rate.x) + offset.y * static_cast<double>(rate.y) + offset.z * static_cast<double>(rate.z);
    return static_cast<float>(std::fmod(static_cast<double>(phase) + turned, period));
}

// The direction lies on the ground, so the wind never lifts the stems, and a wind without a direction holds them still.
math::Vec3 Wind3D::getAlong() const noexcept {
    const math::Vec3 ground{direction.x, 0.0F, direction.z};
    const float length = ground.getLength();
    return length > 0.0F ? ground / length : math::Vec3{};
}

Wind3D::Block Wind3D::pack() const {
    const bool finite = std::isfinite(direction.x) && std::isfinite(direction.y) && std::isfinite(direction.z) && std::isfinite(strength) && std::isfinite(frequency) && std::isfinite(gustLength) && std::isfinite(flutter) && std::isfinite(bendHeight) && std::isfinite(phase.x) && std::isfinite(phase.y) && std::isfinite(phase.z);
    if (!finite || strength < 0.0F || frequency < 0.0F || flutter < 0.0F || flutter > 1.0F || gustLength <= 0.0F || bendHeight <= 0.0F) {
        throw std::invalid_argument("A wind needs finite numbers, a strength and a frequency of 0 or more, a flutter from 0 to 1 and a gust length and a bend height above 0.");
    }

    const math::Vec3 along = getAlong();
    Block block{.direction = {along.x, along.y, along.z, strength}, .settings = {frequency, gustLength, flutter, bendHeight}, .phase = {phase.x, phase.y, phase.z, 0.0F}};

    for (std::size_t index = 0; index < kMaxBenders; ++index) {
        const Bender& bender = benders[index];
        if (!std::isfinite(bender.center.x) || !std::isfinite(bender.center.y) || !std::isfinite(bender.center.z) || !std::isfinite(bender.radius) || bender.radius < 0.0F) {
            throw std::invalid_argument("A bender of a wind needs a finite center and a radius of 0 or more.");
        }

        block.benders[index * 4] = bender.center.x;
        block.benders[index * 4 + 1] = bender.center.y;
        block.benders[index * 4 + 2] = bender.center.z;
        block.benders[index * 4 + 3] = bender.radius;
    }

    return block;
}

} // namespace haylen::graphics3d
