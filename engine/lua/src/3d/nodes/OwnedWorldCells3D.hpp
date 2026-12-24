#pragma once

#include <memory>
#include <vector>

#include "haylen/3d/nodes/WorldCells3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ConnectionScope.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::lua::nodes3d {

// The cells of a world that a script made, with the listeners of their states and the owner that ends them, as the end of their world does. Blocking them changes nothing, since the script decides when they update.
class OwnedWorldCells3D final : public haylen::core::Connection::Link, public std::enable_shared_from_this<OwnedWorldCells3D> {
  public:
    // Makes the cells of the tree, whose world ends with the lifetime.
    OwnedWorldCells3D(lua_State* mainThread, haylen::nodes::NodesPlugin& nodes, haylen::assets::Manager& assets, haylen::nodes3d::NodeTree3D& tree, const haylen::core::Lifetime& world, const haylen::nodes3d::WorldCells3D::Options& options);

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override;
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

    haylen::nodes3d::WorldCells3D cells;
    lua::ObjectEvents events;

    // The points of the call that updates the cells, which the next one reuses.
    std::vector<haylen::math::Vec3> viewers;

  private:
    // Calls the listeners of the state with a table of the change, on the Lua call that made it, so an error reaches its caller, or reported from the main thread.
    void tell(const haylen::nodes3d::WorldCells3D::Change& change);
    void dispatch(lua_State* L, const haylen::nodes3d::WorldCells3D::Change& change);

    lua_State* main;
    bool blocked = false;
    haylen::core::ConnectionScope ending;
};

} // namespace haylen::lua::nodes3d

namespace haylen::lua {

template <> struct Type<haylen::lua::nodes3d::OwnedWorldCells3D> {
    static constexpr const char* kName = "haylen.WorldCells3D";
    using Storage = std::shared_ptr<haylen::lua::nodes3d::OwnedWorldCells3D>;
};

} // namespace haylen::lua
