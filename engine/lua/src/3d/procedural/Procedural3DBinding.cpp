#include "3d/procedural/Procedural3DBinding.hpp"

#include <utility>

#include "3d/graphics/MeshData3DBinding.hpp"
#include "3d/procedural/DistanceField3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::procedural3d {

using haylen::graphics3d::MeshData3D;
using haylen::procedural3d::Geometry3D;

std::shared_ptr<MeshData3D> Procedural3DBinding::makeMesh(Geometry3D geometry) {
    return geometry.isEmpty() ? nullptr : std::make_shared<MeshData3D>(MeshData3D::fromGeometry(std::move(geometry)));
}

void Procedural3DBinding::pushMesh(lua_State* L, const std::shared_ptr<MeshData3D>& mesh) {
    if (!mesh) {
        lua_pushnil(L);
        return;
    }

    lua::Userdata::emplace<MeshData3D>(L, mesh);
}

int Procedural3DBinding::open(lua_State* L) {
    lua_createtable(L, 0, 4);
    DistanceField3DBinding::addFunctions(L);
    return 1;
}

void Procedural3DBinding::install(lua_State* L) {
    DistanceField3DBinding::install(L);
    lua::Binding::preload(L, "haylen.procedural3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::procedural3d
