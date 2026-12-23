#include "3d/navigation/Navigation3DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "3d/navigation/Agent3DBinding.hpp"
#include "3d/navigation/AgentBinding.hpp"
#include "3d/navigation/CrowdBinding.hpp"
#include "3d/navigation/GeometryBinding.hpp"
#include "3d/navigation/NavMeshBinding.hpp"
#include "3d/navigation/NavVolumeBinding.hpp"
#include "3d/navigation/QueryFilterBinding.hpp"
#include "3d/navigation/ScriptedGraph3D.hpp"
#include "3d/navigation/TeleportArcBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "navigation/NavGraphBinding.hpp"

namespace haylen::lua::navigation3d {

int Navigation3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSourceGeometry", &lua::Binding::native<&GeometryBinding::create>},
        {"buildNavMesh", &lua::Binding::native<&NavMeshBinding::build>},
        {"buildNavMeshAsync", &lua::Binding::native<&NavMeshBinding::buildAsync>},
        {"decodeNavMesh", &lua::Binding::native<&NavMeshBinding::decode>},
        {"newCrowd", &lua::Binding::native<&CrowdBinding::create>},
        {"newAgent", &lua::Binding::native<&AgentBinding::create>},
        {"newGraph", &lua::Binding::native<&navigation::NavGraphBinding<ScriptedGraph3D>::create>},
        {"buildVolume", &lua::Binding::native<&NavVolumeBinding::build>},
        {"buildVolumeAsync", &lua::Binding::native<&NavVolumeBinding::buildAsync>},
        {"newTeleportArc", &lua::Binding::native<&TeleportArcBinding::create>},
        {"setMesh", &lua::Binding::native<&Agent3DBinding::setMesh>},
        {"mesh", &lua::Binding::native<&Agent3DBinding::findMesh>},
        {"crowd", &lua::Binding::native<&Agent3DBinding::findCrowd>},
        {"meshOrigin", &lua::Binding::native<&Agent3DBinding::findMeshOrigin>},
        {"agent", &lua::Binding::native<&Agent3DBinding::create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Navigation3DBinding::install(lua_State* L) {
    AgentBinding::install(L);
    Agent3DBinding::install(L);
    GeometryBinding::install(L);
    QueryFilterBinding::install(L);
    NavMeshBinding::install(L);
    NavVolumeBinding::install(L);
    CrowdBinding::install(L);
    navigation::NavGraphBinding<ScriptedGraph3D>::install(L);
    TeleportArcBinding::install(L);
    lua::Binding::preload(L, "haylen.navigation3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::navigation3d
