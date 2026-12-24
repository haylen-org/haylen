#pragma once

#include <memory>
#include <string>

#include "haylen/3d/terrain/TerrainStream3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/lua/ObjectEvents.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::terrain3d {

// A stream of terrain tiles that a script made, with the listeners of its events and the owner that ends it. Blocking it changes nothing, since the script decides when it updates.
class OwnedTerrainStream3D final : public haylen::core::Connection::Link, public std::enable_shared_from_this<OwnedTerrainStream3D> {
  public:
    OwnedTerrainStream3D(lua_State* mainThread, haylen::core::JobSystem& jobs, std::shared_ptr<haylen::terrain3d::TerrainTiles3D> tiles, const haylen::terrain3d::TileSources3D& sources, std::string source, const haylen::terrain3d::TerrainStream3D::Options& options);

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override;
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

    haylen::terrain3d::TerrainStream3D stream;
    lua::ObjectEvents events;

  private:
    // Calls the listeners of the event with a table of the tile, on the Lua call that updates the stream, so an error reaches its caller, or reported from the main thread.
    void tell(const haylen::terrain3d::TerrainStream3D::Change& change);
    void dispatch(lua_State* L, const haylen::terrain3d::TerrainStream3D::Change& change);

    lua_State* main;
    bool blocked = false;
};

} // namespace haylen::lua::terrain3d

namespace haylen::lua {

template <> struct Type<haylen::lua::terrain3d::OwnedTerrainStream3D> {
    static constexpr const char* kName = "haylen.TerrainStream3D";
    using Storage = std::shared_ptr<haylen::lua::terrain3d::OwnedTerrainStream3D>;
};

} // namespace haylen::lua
