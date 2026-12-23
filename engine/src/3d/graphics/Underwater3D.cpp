#include "3d/graphics/Underwater3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <stdexcept>

#include "3d/graphics/WaterUniforms3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

Underwater3D::Underwater3D(graphics::Device& device) : ShaderEffect3D(device, {.package = "underwater3d", .stage = Stage::Scene, .needs = {.depth = true, .probeLight = true}}) {}

void Underwater3D::setWater(const Material3D& value, float height, float waves) {
    water = value;
    level = height;
    reach = waves;
}

std::uint64_t Underwater3D::getRevision(bool sunk) const {
    std::array<float, 9> values{};
    WaterUniforms3D::read(*water, "water_color", std::span(values).first<4>());
    WaterUniforms3D::read(*water, "water_transmission", std::span(values).subspan<4, 4>());
    values.back() = level;

    core::Fnv1a<std::uint64_t> hash;
    for (const float value : values) {
        hash.mix(std::uint64_t{std::bit_cast<std::uint32_t>(value)});
    }

    hash.mix(sunk ? 0U : water->getVersion());
    return hash.getValue();
}

void Underwater3D::checkSettings(const PostSettings3D& settings) const {
    if (!settings.empty()) {
        throw std::invalid_argument("The view under water takes no settings of its own. Set the color and the clearness of the water in its material.");
    }
}

Underwater3D::Result Underwater3D::render(const Frame& frame) {
    PostMaterial3D& material = prepareMaterial(frame);
    WaterUniforms3D::copyWaves(*water, material);

    std::array<float, 24> eyes{};
    float highest = -std::numeric_limits<float>::infinity();
    for (std::size_t eye = 0; eye < frame.eyes.size(); ++eye) {
        const math::Mat4 world = frame.eyes[eye].viewMatrix.getInverse();
        highest = std::max(highest, world.getRow(1).w);
        for (std::size_t row = 0; row < 3; ++row) {
            const math::Vec4 numbers = world.getRow(row);
            std::ranges::copy(std::array{numbers.x, numbers.y, numbers.z, numbers.w}, eyes.begin() + static_cast<std::ptrdiff_t>((eye * 3 + row) * 4));
        }
    }

    std::array<float, 4> color{};
    std::array<float, 4> transmission{};
    WaterUniforms3D::read(*water, "water_color", color);
    WaterUniforms3D::read(*water, "water_transmission", transmission);
    const float distance = transmission[2] > 0.0F ? transmission[2] : kClearDistance;
    std::array<float, 4> extinction{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        extinction[channel] = -std::log(std::clamp(color[channel], 1e-3F, 0.999F)) / distance;
    }

    material.set("under_place", std::array{level, frame.camera.nearPlane, highest > level - reach - kLensReach * frame.camera.nearPlane ? 1.0F : 0.0F, 0.0F});
    material.set("under_extinction", extinction);
    const bool lit = frame.probeLight.isValid();
    if (lit) {
        material.setTexture("under_probes", frame.probeLight);
    }

    const Light light = gatherLight(frame);
    constexpr float kEverySide = 1.0F / math::Math::kPi;
    material.set("under_sky", std::array{light.sky.x, light.sky.y, light.sky.z, 0.0F});
    material.set("under_suns", std::array{light.suns.x, light.suns.y, light.suns.z, 0.0F});
    material.set("under_color", std::array{color[0] * kEverySide, color[1] * kEverySide, color[2] * kEverySide, lit ? 1.0F : 0.0F});
    material.set("under_eyes", eyes);
    return draw(frame);
}

Underwater3D::Light Underwater3D::gatherLight(const Frame& frame) {
    using Type = lighting3d::Light3D::Type;
    Light sum{.sky = frame.skyIlluminance};
    for (const lighting3d::Light3D& light : frame.lights) {
        const bool sky = light.type == Type::Ambient || light.type == Type::Hemisphere;
        if (!light.visible || (!sky && light.type != Type::Directional)) {
            continue;
        }

        // The upper half of the sky of a hemisphere light shines on what faces against its direction.
        const float share = light.type == Type::Ambient ? 1.0F : light.type == Type::Hemisphere ? 0.5F - 0.5F * light.direction.y : std::max(-light.direction.y, 0.0F);
        const math::Color shone = light.getLinearColor();
        (sky ? sum.sky : sum.suns) += math::Vec3{shone.r, shone.g, shone.b} * (light.getStandardIntensity() * share);
        if (light.type == Type::Hemisphere) {
            lighting3d::Light3D below = light;
            below.color = light.groundColor;
            const math::Color ground = below.getLinearColor();
            sum.sky += math::Vec3{ground.r, ground.g, ground.b} * (light.getStandardIntensity() * (1.0F - share));
        }
    }

    return sum;
}

} // namespace haylen::graphics3d
