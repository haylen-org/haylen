#include "3d/navigation/Navigation3DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "3d/navigation/Agent3DBinding.hpp"
#include "3d/navigation/Crowd3DBinding.hpp"
#include "3d/navigation/NavMesh3DBinding.hpp"
#include "3d/navigation/NavQueryFilter3DBinding.hpp"
#include "3d/navigation/NavVolume3DBinding.hpp"
#include "3d/navigation/ScriptedGraph3D.hpp"
#include "3d/navigation/SourceGeometry3DBinding.hpp"
#include "3d/navigation/SteeringAgent3DBinding.hpp"
#include "3d/navigation/TeleportArc3DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "navigation/NavGraphBinding.hpp"

namespace haylen::lua::navigation3d {

int Navigation3DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSourceGeometry", &lua::Binding::native<&SourceGeometry3DBinding::create>},
        {"buildNavMesh", &lua::Binding::native<&NavMesh3DBinding::build>},
        {"buildNavMeshAsync", &lua::Binding::native<&NavMesh3DBinding::buildAsync>},
        {"decodeNavMesh", &lua::Binding::native<&NavMesh3DBinding::decode>},
        {"capabilities", &lua::Binding::native<&NavMesh3DBinding::backendCapabilities>},
        {"newCrowd", &lua::Binding::native<&Crowd3DBinding::create>},
        {"newSteeringAgent", &lua::Binding::native<&SteeringAgent3DBinding::create>},
        {"newGraph", &lua::Binding::native<&navigation::NavGraphBinding<ScriptedGraph3D>::create>},
        {"buildVolume", &lua::Binding::native<&NavVolume3DBinding::build>},
        {"buildVolumeAsync", &lua::Binding::native<&NavVolume3DBinding::buildAsync>},
        {"newTeleportArc", &lua::Binding::native<&TeleportArc3DBinding::create>},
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
    SteeringAgent3DBinding::install(L);
    Agent3DBinding::install(L);
    SourceGeometry3DBinding::install(L);
    NavQueryFilter3DBinding::install(L);
    NavMesh3DBinding::install(L);
    NavVolume3DBinding::install(L);
    Crowd3DBinding::install(L);
    navigation::NavGraphBinding<ScriptedGraph3D>::install(L);
    TeleportArc3DBinding::install(L);
    lua::Binding::preload(L, "haylen.navigation3d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::navigation3d
