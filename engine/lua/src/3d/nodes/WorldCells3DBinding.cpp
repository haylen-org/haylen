#include "3d/nodes/WorldCells3DBinding.hpp"

#include <lua.hpp>

#include <optional>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "3d/nodes/Nodes3DBinding.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/NodeBinding.hpp"
#include "nodes/NodesBinding.hpp"
#include "nodes/WorldBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::nodes3d {

using haylen::nodes3d::Node3D;
using haylen::nodes3d::NodeTree3D;
using haylen::nodes3d::WorldCells3D;
using lua::nodes::NodeBinding;

OwnedWorldCells3D& WorldCells3DBinding::check(lua_State* L) {
    return lua::Userdata::check<OwnedWorldCells3D>(L, 1);
}

int WorldCells3DBinding::create(lua_State* L) {
    NodeBinding::pushWorldTree(L, 1, haylen::nodes::Dimension::ThreeD);
    lua_pop(L, 1);
    haylen::nodes::World& world = lua::nodes::WorldBinding::check(L, 1);
    const std::shared_ptr<NodeTree3D> tree = std::static_pointer_cast<NodeTree3D>(world.getTree(haylen::nodes::Dimension::ThreeD));
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kOptionFields});
    WorldCells3D::Options options;
    if (fields) {
        fields->read("loadDistance", options.loadDistance);
        fields->read("farDistance", options.farDistance);
        fields->read("unloadMargin", options.unloadMargin);
        fields->read("maxLoads", options.maxLoads);
        fields->read("retryDelay", options.retryDelay);
        fields->read("fadeDuration", options.fadeDuration);
        if (fields->push("parent")) {
            options.parent = lua::Userdata::check<Node3D>(L, lua_absindex(L, -1));
            lua_pop(L, 1);
        }
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const int owner = lua::Owners::pushOwner(L, fields);
    const NodeBinding::CallScope scope(L);
    auto cells = std::make_shared<OwnedWorldCells3D>(lua::Runtime::getMainThread(L), engine.getService<haylen::nodes::NodesPlugin>(), engine.getAssets(), *tree, world.getLifetime(), options);
    lua::Owners::add(L, owner, cells);
    lua::Userdata::emplace<OwnedWorldCells3D>(L, std::move(cells));
    lua::Owners::hold(L, owner);
    return 1;
}

std::shared_ptr<const haylen::nodes::Prefab> WorldCells3DBinding::readPrefab(lua_State* L, const lua::Options& fields, const char* field) {
    if (!fields.push(field)) {
        return nullptr;
    }

    std::shared_ptr<const haylen::nodes::Prefab> prefab;
    if (lua_type(L, -1) == LUA_TSTRING) {
        prefab = std::make_shared<const haylen::nodes::Prefab>(haylen::nodes::Prefab::of(lua::Stack::read<std::string>(L, -1), haylen::nodes::Dimension::ThreeD));
    } else {
        prefab = lua::Userdata::checkShared<haylen::nodes::Prefab>(L, lua_absindex(L, -1));
    }

    lua_pop(L, 1);
    return prefab;
}

// Adds a cell with `add({name = 'harbor', prefab = 'city/harbor.prefab', bounds = box})`.
int WorldCells3DBinding::add(lua_State* L) {
    OwnedWorldCells3D& owned = check(L);
    const lua::Options fields(L, 2, {kCellFields});
    WorldCells3D::Cell cell;
    fields.read("name", cell.name);
    cell.prefab = readPrefab(L, fields, "prefab");
    cell.farPrefab = readPrefab(L, fields, "farPrefab");
    fields.read("position", cell.position);
    fields.read("rotation", cell.rotation);
    if (!fields.push("bounds")) {
        throw std::invalid_argument("A cell of a world needs its \"bounds\", the box around everything that it holds.");
    }

    cell.bounds = lua::Stack::read<haylen::math::Box3D>(L, -1);
    lua_pop(L, 1);
    cell.overrides = NodeBinding::readOverrides(L, 2);
    fields.read("group", cell.group);
    fields.read("loadDistance", cell.loadDistance);
    fields.read("farScreenSize", cell.farScreenSize);
    owned.cells.add(std::move(cell));
    return 0;
}

int WorldCells3DBinding::remove(lua_State* L) {
    const NodeBinding::CallScope scope(L);
    lua::Stack::push(L, check(L).cells.remove(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int WorldCells3DBinding::contains(lua_State* L) {
    lua::Stack::push(L, check(L).cells.contains(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int WorldCells3DBinding::names(lua_State* L) {
    lua::Stack::push(L, check(L).cells.getNames());
    return 1;
}

int WorldCells3DBinding::state(lua_State* L) {
    lua::Stack::push(L, check(L).cells.getState(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int WorldCells3DBinding::node(lua_State* L) {
    NodeBinding::pushNode(L, check(L).cells.getNode(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int WorldCells3DBinding::overrides(lua_State* L) {
    lua::JsonConverter::push(L, check(L).cells.getOverrides(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int WorldCells3DBinding::setOverrides(lua_State* L) {
    luaL_checktype(L, 3, LUA_TTABLE);
    check(L).cells.setOverrides(lua::Stack::read<std::string_view>(L, 2), NodeBinding::toOverrides(L, 3));
    return 0;
}

int WorldCells3DBinding::saveOverrides(lua_State* L) {
    check(L).cells.saveOverrides(lua::Stack::read<std::string_view>(L, 2));
    return 0;
}

int WorldCells3DBinding::count(lua_State* L) {
    lua::Stack::push(L, check(L).cells.count(lua::Stack::read<WorldCells3D::State>(L, 2)));
    return 1;
}

// A viewer written as a table holds numbers or named fields, and a list holds vectors or nothing.
bool WorldCells3DBinding::isList(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return false;
    }

    const int first = lua_rawgeti(L, index, 1);
    lua_pop(L, 1);
    if (first != LUA_TNIL) {
        return first != LUA_TNUMBER;
    }

    lua_pushnil(L);
    if (lua_next(L, index) == 0) {
        return true;
    }

    lua_pop(L, 2);
    return false;
}

void WorldCells3DBinding::updateCells(lua_State* L, OwnedWorldCells3D& owned, float deltaSeconds) {
    if (isList(L, 2)) {
        lua::Stack::readInto(L, 2, owned.viewers);
    } else {
        owned.viewers.assign(1, lua::Stack::read<haylen::math::Vec3>(L, 2));
    }

    const NodeBinding::CallScope scope(L);
    owned.cells.update(owned.viewers, deltaSeconds);
}

int WorldCells3DBinding::update(lua_State* L) {
    updateCells(L, check(L), lua::Stack::read<float>(L, 3));
    return 0;
}

// Updates the cells for the viewers with `loadAsync(viewers[, {owner, cancel}])` and returns the promise of the failures of what came into reach, which rejects once the cells end.
int WorldCells3DBinding::loadAsync(lua_State* L) {
    lua_settop(L, 3);
    lua::Promise::checkOptions(L, 3);
    const std::shared_ptr<OwnedWorldCells3D> owned = lua::Userdata::checkShared<OwnedWorldCells3D>(L, 1);
    updateCells(L, *owned, 0.0F);

    const lua::Promise promise(lua::Runtime::getEngine(L));
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // What waits for the end of the cells goes once the load settles, since an app may load again and again on its way through a world.
    const auto ending = std::make_shared<haylen::core::Connection>();
    // clang-format off
    promise.tie(L, 3, "cells:loadAsync", [cancellation, ending] {
        cancellation->end();
        ending->disconnect();
    });
    // clang-format on

    const haylen::core::Lifetime running = lua::Runtime::getEngine(L).getService<lua::ScriptPlugin>().getLifetime();
    // clang-format off
    *ending = owned->cells.getLifetime().onEnd([promise, running] {
        if (!running.isEnded()) {
            promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The cells ended before everything in reach stood."});
        }
    });
    owned->cells.whenReady([promise, ending](const std::vector<std::string>& failures) {
        ending->disconnect();
        promise.resolve(failures.empty() ? haylen::core::Json::array() : haylen::core::Json(failures));
    }, cancellation->getLifetime());
    // clang-format on
    promise.push(L);
    return 1;
}

// Listens with `on(state, listener[, {owner}])` to the cells that enter a state, and returns the connection, which ends with the owner or the default owner.
int WorldCells3DBinding::on(lua_State* L) {
    check(L).events.connect(L, 2);
    return 1;
}

int WorldCells3DBinding::destroy(lua_State* L) {
    const NodeBinding::CallScope scope(L);
    check(L).cells.destroy();
    return 0;
}

int WorldCells3DBinding::root(lua_State* L) {
    NodeBinding::pushNode(L, check(L).cells.getRoot());
    return 1;
}

int WorldCells3DBinding::cellCount(lua_State* L) {
    lua::Stack::push(L, check(L).cells.size());
    return 1;
}

int WorldCells3DBinding::progress(lua_State* L) {
    lua::Stack::push(L, check(L).cells.getProgress());
    return 1;
}

int WorldCells3DBinding::destroyed(lua_State* L) {
    lua::Stack::push(L, !check(L).isConnected());
    return 1;
}

template <auto Member> int WorldCells3DBinding::getOption(lua_State* L) {
    lua::Stack::push(L, check(L).cells.getOptions().*Member);
    return 1;
}

template <auto Member> int WorldCells3DBinding::setOption(lua_State* L) {
    WorldCells3D& cells = check(L).cells;
    WorldCells3D::Options options = cells.getOptions();
    options.*Member = lua::Stack::read<std::remove_cvref_t<decltype(options.*Member)>>(L, 3);
    cells.setOptions(options);
    return 0;
}

void WorldCells3DBinding::install(lua_State* L) {
    using Options = WorldCells3D::Options;
    lua::ClassBuilder<OwnedWorldCells3D> cells(L);
    cells.function("add", &lua::Binding::native<&add>).function("remove", &lua::Binding::native<&remove>).function("contains", &lua::Binding::native<&contains>).function("names", &lua::Binding::native<&names>).function("state", &lua::Binding::native<&state>).function("node", &lua::Binding::native<&node>).function("overrides", &lua::Binding::native<&overrides>).function("setOverrides", &lua::Binding::native<&setOverrides>).function("saveOverrides", &lua::Binding::native<&saveOverrides>).function("count", &lua::Binding::native<&count>).function("update", &lua::Binding::native<&update>).function("loadAsync", &lua::Binding::native<&loadAsync>).function("on", &lua::Binding::native<&on>).function("destroy", &lua::Binding::native<&destroy>);
    cells.property("root", &lua::Binding::native<&root>).property("cellCount", &lua::Binding::native<&cellCount>).property("progress", &lua::Binding::native<&progress>).property("destroyed", &lua::Binding::native<&destroyed>);
    cells.property("loadDistance", &lua::Binding::native<&getOption<&Options::loadDistance>>, &lua::Binding::native<&setOption<&Options::loadDistance>>).property("farDistance", &lua::Binding::native<&getOption<&Options::farDistance>>, &lua::Binding::native<&setOption<&Options::farDistance>>).property("unloadMargin", &lua::Binding::native<&getOption<&Options::unloadMargin>>, &lua::Binding::native<&setOption<&Options::unloadMargin>>).property("maxLoads", &lua::Binding::native<&getOption<&Options::maxLoads>>, &lua::Binding::native<&setOption<&Options::maxLoads>>).property("retryDelay", &lua::Binding::native<&getOption<&Options::retryDelay>>, &lua::Binding::native<&setOption<&Options::retryDelay>>).property("fadeDuration", &lua::Binding::native<&getOption<&Options::fadeDuration>>, &lua::Binding::native<&setOption<&Options::fadeDuration>>).install();
}

} // namespace haylen::lua::nodes3d
