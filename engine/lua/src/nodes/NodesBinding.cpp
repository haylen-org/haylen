#include "nodes/NodesBinding.hpp"

#include <array>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/ComponentBinding.hpp"
#include "nodes/ComponentEvents.hpp"
#include "nodes/WorldBinding.hpp"

namespace haylen::lua::nodes {

void NodesBinding::pushPrefab(lua_State* L, std::shared_ptr<haylen::nodes::Prefab> prefab) {
    lua::Userdata::emplace<haylen::nodes::Prefab>(L, std::move(prefab));
}

const haylen::nodes::Prefab& NodesBinding::checkPrefab(lua_State* L, int index) {
    return lua::Userdata::check<haylen::nodes::Prefab>(L, index);
}

int NodesBinding::newPrefab(lua_State* L) {
    pushPrefab(L, std::make_shared<haylen::nodes::Prefab>(haylen::nodes::Prefab::parse(lua::JsonConverter::read(L, 1))));
    return 1;
}

int NodesBinding::prefabDescription(lua_State* L) {
    lua::JsonConverter::push(L, checkPrefab(L, 1).getDescription());
    return 1;
}

int NodesBinding::prefabDimension(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(checkPrefab(L, 1).getDimension()));
    return 1;
}

int NodesBinding::setBuildBudget(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().setBuildBudget(lua::Stack::read<double>(L, 1));
    return 0;
}

int NodesBinding::buildBudget(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::nodes::NodesPlugin>().getBuildBudget());
    return 1;
}

int NodesBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newPrefab", &lua::Binding::native<&newPrefab>},
        {"newWorld", &lua::Binding::native<&WorldBinding::create>},
        {"addComponentType", &lua::Binding::native<&ComponentBinding::addType>},
        {"addComponentEvents", &lua::Binding::native<&ComponentEvents::addSource>},
        {"componentTypes", &lua::Binding::native<&ComponentBinding::types>},
        {"setBuildBudget", &lua::Binding::native<&setBuildBudget>},
        {"buildBudget", &lua::Binding::native<&buildBudget>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void NodesBinding::install(lua_State* L) {
    WorldBinding::install(L);
    lua::ClassBuilder<haylen::nodes::Prefab>(L).property("description", &lua::Binding::native<&prefabDescription>).property("dimension", &lua::Binding::native<&prefabDimension>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::nodes::Prefab>>).install();
    lua::Binding::preload(L, "haylen.nodes", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::nodes
