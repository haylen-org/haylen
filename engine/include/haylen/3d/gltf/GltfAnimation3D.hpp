#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/animation/Interpolation.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// Keyframes that move properties of the file over time in seconds: the translation, rotation, scale or morph weights of nodes, or any property that a pointer of `KHR_animation_pointer` names. Each channel connects one property to a sampler, whose input accessor holds the times and whose output accessor holds the values.
struct GltfAnimation3D {
    // The property of a node that a channel animates, or the pointer of `KHR_animation_pointer`, whose channel names its property in `pointer`.
    enum class Path : std::uint8_t {
        Translation,
        Rotation,
        Scale,
        Weights,
        Pointer,
    };

    struct Sampler {
        std::size_t input = 0;
        std::size_t output = 0;
        // How values between keyframes come: the value of the keyframe before, a straight line, or a cubic spline whose output holds an in tangent, a value and an out tangent for each keyframe, since glTF has no Bezier keys.
        animation::Interpolation interpolation = animation::Interpolation::Linear;
        core::Json extras;
        core::Json extensions;
    };

    // A channel of a core path names its node, and a channel of the path `Pointer` names no node and holds the JSON pointer of the property it animates, such as `/materials/0/pbrMetallicRoughness/baseColorFactor`.
    struct Channel {
        std::size_t sampler = 0;
        std::optional<std::size_t> node;
        Path path = Path::Translation;
        std::string pointer;
        core::Json extras;
        core::Json extensions;
        core::Json targetExtras;
        core::Json targetExtensions;
    };

    std::string name;
    std::vector<Channel> channels;
    std::vector<Sampler> samplers;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfAnimation3D::Path> : EnumTable<haylen::gltf::GltfAnimation3D::Path> {
    static constexpr std::array<Entry, 5> kNames{{{"translation", Value::Translation}, {"rotation", Value::Rotation}, {"scale", Value::Scale}, {"weights", Value::Weights}, {"pointer", Value::Pointer}}};
};

} // namespace haylen::core
