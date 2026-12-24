#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gltf {

// A light of the extension `KHR_lights_punctual` that a node places, which shines along negative `z` of its node. The color is linear, the intensity of a directional light is in lux and that of a point or spot light in candela, and the range is the distance in meters where the light of a point or spot light reaches zero, endless without one. The cone of a spot light runs from its inner angle, where it starts to fade, to its outer angle, where it ends, both in radians from its direction.
struct GltfLight3D {
    enum class Type : std::uint8_t {
        Directional,
        Point,
        Spot,
    };

    struct Spot {
        float innerConeAngle = 0.0F;
        float outerConeAngle = math::Math::kPi / 4.0F;
    };

    std::string name;
    Type type = Type::Directional;
    math::Vec3 color{1.0F, 1.0F, 1.0F};
    float intensity = 1.0F;
    std::optional<float> range;
    Spot spot;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfLight3D::Type> : EnumTable<haylen::gltf::GltfLight3D::Type> {
    static constexpr std::array<Entry, 3> kNames{{{"directional", Value::Directional}, {"point", Value::Point}, {"spot", Value::Spot}}};
};

} // namespace haylen::core
