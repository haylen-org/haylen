#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// What a view of 3D shows in place of the light of its surfaces, to find out why a scene looks or runs the way it does: the edges of its triangles, their normals, a checker along their texture coordinates, how many surfaces cover each pixel, how many lights reach it, the cascade of the sun, the mip level of its texture, the level of detail of its mesh, a value of its material, its motion or its depth.
enum class DebugView3D : std::uint8_t {
    None,
    Wireframe,
    Normals,
    Uvs,
    Overdraw,
    LightComplexity,
    Cascades,
    MipLevels,
    Lods,
    BaseColor,
    Roughness,
    Metallic,
    Occlusion,
    Velocity,
    Depth,
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::DebugView3D> : EnumTable<haylen::graphics3d::DebugView3D> {
    static constexpr std::array<Entry, 15> kNames{{{"none", Value::None}, {"wireframe", Value::Wireframe}, {"normals", Value::Normals}, {"uvs", Value::Uvs}, {"overdraw", Value::Overdraw}, {"lightComplexity", Value::LightComplexity}, {"cascades", Value::Cascades}, {"mipLevels", Value::MipLevels}, {"lods", Value::Lods}, {"baseColor", Value::BaseColor}, {"roughness", Value::Roughness}, {"metallic", Value::Metallic}, {"occlusion", Value::Occlusion}, {"velocity", Value::Velocity}, {"depth", Value::Depth}}};
};

} // namespace haylen::core
