#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

template <> struct Type<haylen::particles3d::MeshShape3D> {
    static constexpr const char* kName = "haylen.MeshShape3D";
    using Storage = std::shared_ptr<haylen::particles3d::MeshShape3D>;
};

} // namespace haylen::lua

namespace haylen::lua::particles3d {

// Installs the `MeshShape3D` class of `haylen.particles3d`, the surface, the inside and the edges of a mesh that emitters spawn particles at.
class MeshShape3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a shape with `newMeshShape(meshData[, {volumeSegments, edgeAngle, skinWeights}])`.
    static int newMeshShape(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kFields{"volumeSegments", "edgeAngle", "skinWeights"};

    // Bends the places by the pose of a skin with `shape:setPose(skin, pose)`.
    static int setPose(lua_State* L);
};

} // namespace haylen::lua::particles3d
