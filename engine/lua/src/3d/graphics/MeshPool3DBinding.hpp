#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/MeshPool3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::MeshPool3D> {
    static constexpr const char* kName = "haylen.MeshPool3D";
    using Storage = haylen::graphics3d::MeshPool3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `MeshPool3D` class of `haylen.graphics3d`, the buffers that many meshes share, which `graphics3d.newMeshPool` makes and the option `pool` of a mesh takes.
class MeshPool3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes a pool with `newMeshPool({attributes, layout, vertices, indices, label})`, whose options all have a default.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kOptionFields{"attributes", "layout", "vertices", "indices", "label"};

    static int getAttributes(lua_State* L);
};

} // namespace haylen::lua::graphics3d
