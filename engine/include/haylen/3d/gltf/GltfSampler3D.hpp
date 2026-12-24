#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::gltf {

// How a texture filters its texels when it grows and shrinks on the screen and how it repeats along each axis. A filter that the file leaves out is the choice of the renderer.
struct GltfSampler3D {
    enum class Filter : std::uint8_t {
        Nearest,
        Linear,
        NearestMipmapNearest,
        LinearMipmapNearest,
        NearestMipmapLinear,
        LinearMipmapLinear,
    };

    enum class Wrap : std::uint8_t {
        ClampToEdge,
        MirroredRepeat,
        Repeat,
    };

    std::string name{};

    // The filter of a texture that grows, which is only `Nearest` or `Linear`, and of a texture that shrinks.
    std::optional<Filter> magFilter{};
    std::optional<Filter> minFilter{};
    Wrap wrapS = Wrap::Repeat;
    Wrap wrapT = Wrap::Repeat;
    core::Json extras{};
    core::Json extensions{};
};

} // namespace haylen::gltf

namespace haylen::core {

template <> struct EnumNames<haylen::gltf::GltfSampler3D::Filter> : EnumTable<haylen::gltf::GltfSampler3D::Filter> {
    static constexpr std::array<Entry, 6> kNames{{{"nearest", Value::Nearest}, {"linear", Value::Linear}, {"nearestMipmapNearest", Value::NearestMipmapNearest}, {"linearMipmapNearest", Value::LinearMipmapNearest}, {"nearestMipmapLinear", Value::NearestMipmapLinear}, {"linearMipmapLinear", Value::LinearMipmapLinear}}};
};

template <> struct EnumNames<haylen::gltf::GltfSampler3D::Wrap> : EnumTable<haylen::gltf::GltfSampler3D::Wrap> {
    static constexpr std::array<Entry, 3> kNames{{{"clampToEdge", Value::ClampToEdge}, {"mirroredRepeat", Value::MirroredRepeat}, {"repeat", Value::Repeat}}};
};

} // namespace haylen::core
