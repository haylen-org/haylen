#include "2d/navigation/Navigation2DBinding.hpp"

#include <lua.hpp>

#include <array>

#include "2d/navigation/AgentBinding.hpp"
#include "2d/navigation/AvoidanceBinding.hpp"
#include "2d/navigation/CrowdBinding.hpp"
#include "2d/navigation/GeometryBinding.hpp"
#include "2d/navigation/NavGridBinding.hpp"
#include "2d/navigation/NavMeshBinding.hpp"
#include "2d/navigation/QueryFilterBinding.hpp"
#include "2d/navigation/ScriptedGraph2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "navigation/NavGraphBinding.hpp"

namespace haylen::lua::navigation2d {

int Navigation2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newSourceGeometry", &lua::Binding::native<&GeometryBinding::create>},
        {"buildNavMesh", &lua::Binding::native<&NavMeshBinding::build>},
        {"buildNavMeshAsync", &lua::Binding::native<&NavMeshBinding::buildAsync>},
        {"decodeNavMesh", &lua::Binding::native<&NavMeshBinding::decode>},
        {"newCrowd", &lua::Binding::native<&CrowdBinding::create>},
        {"newAgent", &lua::Binding::native<&AgentBinding::create>},
        {"newAvoidance", &lua::Binding::native<&AvoidanceBinding::create>},
        {"newGraph", &lua::Binding::native<&navigation::NavGraphBinding<ScriptedGraph2D>::create>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    NavGridBinding::addFunctions(L);
    return 1;
}

void Navigation2DBinding::install(lua_State* L) {
    NavGridBinding::install(L);
    navigation::NavGraphBinding<ScriptedGraph2D>::install(L);
    AgentBinding::install(L);
    AvoidanceBinding::install(L);
    GeometryBinding::install(L);
    QueryFilterBinding::install(L);
    NavMeshBinding::install(L);
    CrowdBinding::install(L);
    lua::Binding::preload(L, "haylen.navigation2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::navigation2d
