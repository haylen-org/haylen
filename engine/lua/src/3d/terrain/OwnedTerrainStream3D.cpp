#include "3d/terrain/OwnedTerrainStream3D.hpp"

#include <lua.hpp>

#include <type_traits>
#include <utility>

#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::terrain3d {

using haylen::terrain3d::TerrainStream3D;
using lua::nodes::NodeBinding;

OwnedTerrainStream3D::OwnedTerrainStream3D(lua_State* mainThread, haylen::core::JobSystem& jobs, std::shared_ptr<haylen::terrain3d::TerrainTiles3D> tiles, const haylen::terrain3d::TileSources3D& sources, std::string source, const TerrainStream3D::Options& options) : stream(jobs, std::move(tiles), sources, std::move(source), options), events("stream of terrain tiles", std::type_identity<TerrainStream3D::Event>{}), main(mainThread) {
    stream.changed.connect([this](const TerrainStream3D::Change& change) { tell(change); });
}

void OwnedTerrainStream3D::disconnect() {
    stream.destroy();
}

bool OwnedTerrainStream3D::isConnected() const noexcept {
    return !stream.getLifetime().isEnded();
}

// A listener may let go of the last reference to the stream, which stays until the last listener returns.
void OwnedTerrainStream3D::tell(const TerrainStream3D::Change& change) {
    if (!events.isHeard(change.event)) {
        return;
    }

    const std::shared_ptr<OwnedTerrainStream3D> held = weak_from_this().lock();
    if (lua_State* const calling = NodeBinding::getCalling()) {
        dispatch(calling, change);
        return;
    }

    // clang-format off
    lua::Runtime::runReporting(main, [this, &change] {
        lua::Runtime::protectedRun(main, [this, &change](lua_State* L) { dispatch(L, change); });
    });
    // clang-format on
}

void OwnedTerrainStream3D::dispatch(lua_State* L, const TerrainStream3D::Change& change) {
    lua_createtable(L, 0, 3);
    lua_pushinteger(L, change.key.column);
    lua_setfield(L, -2, "column");
    lua_pushinteger(L, change.key.row);
    lua_setfield(L, -2, "row");
    if (!change.error.empty()) {
        lua::Stack::push(L, change.error);
        lua_setfield(L, -2, "error");
    }

    events.dispatch(L, change.event, 1);
}

} // namespace haylen::lua::terrain3d
