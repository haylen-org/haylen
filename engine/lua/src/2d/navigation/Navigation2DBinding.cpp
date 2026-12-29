#include "2d/navigation/Navigation2DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "2d/navigation/Agent2DBinding.hpp"
#include "2d/navigation/Avoidance2DBinding.hpp"
#include "2d/navigation/Crowd2DBinding.hpp"
#include "2d/navigation/NavGrid2DBinding.hpp"
#include "2d/navigation/NavMesh2DBinding.hpp"
#include "2d/navigation/NavQueryFilter2DBinding.hpp"
#include "2d/navigation/ScriptedGraph2D.hpp"
#include "2d/navigation/SourceGeometry2DBinding.hpp"
#include "2d/navigation/SteeringAgent2DBinding.hpp"
#include "haylen/lua/Binding.hpp"
#include "navigation/NavGraphBinding.hpp"

namespace haylen::lua::navigation2d {

int Navigation2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSourceGeometry", &lua::Binding::native<&SourceGeometry2DBinding::create>},
        {"buildNavMesh", &lua::Binding::native<&NavMesh2DBinding::build>},
        {"buildNavMeshAsync", &lua::Binding::native<&NavMesh2DBinding::buildAsync>},
        {"decodeNavMesh", &lua::Binding::native<&NavMesh2DBinding::decode>},
        {"capabilities", &lua::Binding::native<&NavMesh2DBinding::backendCapabilities>},
        {"newCrowd", &lua::Binding::native<&Crowd2DBinding::create>},
        {"newSteeringAgent", &lua::Binding::native<&SteeringAgent2DBinding::create>},
        {"newAvoidance", &lua::Binding::native<&Avoidance2DBinding::create>},
        {"newGraph", &lua::Binding::native<&navigation::NavGraphBinding<ScriptedGraph2D>::create>},
        {"setMesh", &lua::Binding::native<&Agent2DBinding::setMesh>},
        {"mesh", &lua::Binding::native<&Agent2DBinding::findMesh>},
        {"crowd", &lua::Binding::native<&Agent2DBinding::findCrowd>},
        {"agent", &lua::Binding::native<&Agent2DBinding::create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    NavGrid2DBinding::addFunctions(L);
    return 1;
}

void Navigation2DBinding::install(lua_State* L) {
    NavGrid2DBinding::install(L);
    navigation::NavGraphBinding<ScriptedGraph2D>::install(L);
    SteeringAgent2DBinding::install(L);
    Agent2DBinding::install(L);
    Avoidance2DBinding::install(L);
    SourceGeometry2DBinding::install(L);
    NavQueryFilter2DBinding::install(L);
    NavMesh2DBinding::install(L);
    Crowd2DBinding::install(L);
    lua::Binding::preload(L, "haylen.navigation2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::navigation2d
