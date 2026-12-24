#include "3d/terrain/TerrainStream3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "3d/terrain/TerrainTiles3DBinding.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "nodes/NodeBinding.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::terrain3d {

using haylen::terrain3d::TerrainStream3D;
using haylen::terrain3d::TerrainTiles3D;
using lua::nodes::NodeBinding;

OwnedTerrainStream3D& TerrainStream3DBinding::check(lua_State* L) {
    return lua::Userdata::check<OwnedTerrainStream3D>(L, 1);
}

// Loads tiles with `newStream(tiles, {source, maxJobs, owner})`, where `source` is the name that the app or a plugin added its source under.
int TerrainStream3DBinding::newStream(lua_State* L) {
    std::shared_ptr<TerrainTiles3D> streamed = lua::Userdata::checkShared<TerrainTiles3D>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFields});
    TerrainStream3D::Options options;
    std::string source;
    if (fields) {
        fields->read("source", source);
        fields->read("maxJobs", options.maxJobs);
    }

    if (source.empty()) {
        throw std::invalid_argument("A stream of terrain tiles needs its \"source\", the name of what fills the tiles, such as \"ocean-kit.sea-floor\".");
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    auto stream = std::make_shared<OwnedTerrainStream3D>(lua::Runtime::getMainThread(L), engine.getJobs(), std::move(streamed), engine.getService<haylen::terrain3d::Terrain3DPlugin>().getTileSources(), std::move(source), options);
    const int owner = lua::Owners::pushOwner(L, fields);
    if (owner != 0) {
        lua::Owners::add(L, owner, stream);
    }

    lua::Userdata::emplace<OwnedTerrainStream3D>(L, std::move(stream));
    lua::Owners::hold(L, owner);
    return 1;
}

int TerrainStream3DBinding::update(lua_State* L) {
    const std::shared_ptr<OwnedTerrainStream3D> owned = lua::Userdata::checkShared<OwnedTerrainStream3D>(L, 1);
    const haylen::math::Vec3 viewer = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const NodeBinding::CallScope scope(L);
    owned->stream.update(viewer);
    return 0;
}

// Listens with `on(event, listener[, {owner}])` to what happens to the tiles, and returns the connection, which ends with the owner or the default owner.
int TerrainStream3DBinding::on(lua_State* L) {
    check(L).events.connect(L, 2);
    return 1;
}

int TerrainStream3DBinding::destroy(lua_State* L) {
    check(L).stream.destroy();
    return 0;
}

int TerrainStream3DBinding::tiles(lua_State* L) {
    lua::Userdata::emplace<TerrainTiles3D>(L, check(L).stream.getTiles());
    return 1;
}

int TerrainStream3DBinding::pendingCount(lua_State* L) {
    lua::Stack::push(L, check(L).stream.getPendingCount());
    return 1;
}

int TerrainStream3DBinding::destroyed(lua_State* L) {
    lua::Stack::push(L, !check(L).isConnected());
    return 1;
}

void TerrainStream3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newStream", &lua::Binding::native<&newStream>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void TerrainStream3DBinding::install(lua_State* L) {
    lua::ClassBuilder<OwnedTerrainStream3D>(L).function("update", &lua::Binding::native<&update>).function("on", &lua::Binding::native<&on>).function("destroy", &lua::Binding::native<&destroy>).property("tiles", &lua::Binding::native<&tiles>).property("pendingCount", &lua::Binding::native<&pendingCount>).property("destroyed", &lua::Binding::native<&destroyed>).install();
}

} // namespace haylen::lua::terrain3d
