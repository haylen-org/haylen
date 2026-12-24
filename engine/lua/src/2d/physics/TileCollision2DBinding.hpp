#pragma once

#include <array>
#include <memory>
#include <string_view>
#include <utility>

#include "haylen/2d/physics/TileCollision2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Type.hpp"
#include "physics/SharedHelper.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TileCollision2D>> {
    static constexpr const char* kName = "haylen.TileCollision2D";
    using Storage = std::shared_ptr<lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TileCollision2D>>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

// Installs the `TileCollision2D` class of `haylen.physics2d` and the `addTileCollision` method of worlds, which gives a map of `haylen.tiled` its static bodies.
class TileCollision2DBinding final {
  public:
    static void install(lua_State* L);

    // Adds the collision of a map with `world:addTileCollision(map, {owner})`, which follows the edits of the map before each step and ends with `destroy`, its owner or the world. Its user value is the world object, which its bodies belong to.
    static int addTileCollision(lua_State* L);

  private:
    using Scripted = lua::physics::SharedHelper<haylen::physics2d::PhysicsWorld2D, haylen::physics2d::TileCollision2D>;

    // The tile collisions with an owner by their address, held weakly, so an owner that ends finds the object that the world keeps.
    static constexpr const char* kCollisions = "haylen.tileCollisions2D";

    // Ends the collision when its owner ends.
    class OwnerLink final : public haylen::core::Connection::Link {
      public:
        OwnerLink(lua_State* L, std::weak_ptr<Scripted> value) : state(lua::Runtime::getMainThread(L)), collision(std::move(value)) {}

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

      private:
        lua_State* state;
        std::weak_ptr<Scripted> collision;
        bool blocked = false;
    };

    static constexpr std::array<std::string_view, 1> kOptionFields{"owner"};

    [[nodiscard]] static haylen::physics2d::TileCollision2D& check(lua_State* L);
    static int bodies(lua_State* L);
    static int update(lua_State* L);
};

} // namespace haylen::lua::physics2d
