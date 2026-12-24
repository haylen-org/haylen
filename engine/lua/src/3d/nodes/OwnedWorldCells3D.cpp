#include "3d/nodes/OwnedWorldCells3D.hpp"

#include <lua.hpp>

#include <type_traits>

#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "nodes/NodeBinding.hpp"

namespace haylen::lua::nodes3d {

using haylen::nodes3d::WorldCells3D;
using lua::nodes::NodeBinding;

OwnedWorldCells3D::OwnedWorldCells3D(lua_State* mainThread, haylen::nodes::NodesPlugin& nodes, haylen::assets::Manager& assets, haylen::nodes3d::NodeTree3D& tree, const haylen::core::Lifetime& world, const WorldCells3D::Options& options) : cells(nodes, assets, tree, options), events("set of world cells", std::type_identity<WorldCells3D::State>{}), main(mainThread) {
    cells.stateChanged.connect([this](const WorldCells3D::Change& change) { tell(change); });
    ending.add(world.onEnd([this] { cells.destroy(); }));
}

void OwnedWorldCells3D::disconnect() {
    cells.destroy();
}

bool OwnedWorldCells3D::isConnected() const noexcept {
    return !cells.getLifetime().isEnded();
}

// A listener may let go of the last reference to the cells, which stay until the last listener returns.
void OwnedWorldCells3D::tell(const WorldCells3D::Change& change) {
    if (!events.isHeard(change.state)) {
        return;
    }

    const std::shared_ptr<OwnedWorldCells3D> held = weak_from_this().lock();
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

void OwnedWorldCells3D::dispatch(lua_State* L, const WorldCells3D::Change& change) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, change.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, change.state);
    lua_setfield(L, -2, "state");
    if (!change.error.empty()) {
        lua::Stack::push(L, change.error);
        lua_setfield(L, -2, "error");
    }

    events.dispatch(L, change.state, 1);
}

} // namespace haylen::lua::nodes3d
