#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/OccluderMesh3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<const haylen::graphics3d::OccluderMesh3D> {
    static constexpr const char* kName = "haylen.OccluderMesh3D";
    using Storage = std::shared_ptr<const haylen::graphics3d::OccluderMesh3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `OccluderMesh3D` class of `haylen.graphics3d`, the few triangles of a mesh that hide what lies behind it, which `graphics3d.newOccluderMesh` makes and the occluders of render worlds take.
class OccluderMesh3DBinding final {
  public:
    static void install(lua_State* L);

    // Makes the shape from the data of a mesh with `newOccluderMesh(data, {triangles, maxError})`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kOptionFields{"triangles", "maxError"};

    static int getTriangleCount(lua_State* L);
    static int getClosed(lua_State* L);
    static int getSphere(lua_State* L);
};

} // namespace haylen::lua::graphics3d
