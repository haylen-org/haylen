#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "2d/physics/ScriptedOwner.hpp"
#include "haylen/2d/physics/TileCollision2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<lua::physics2d::ScriptedOwner<haylen::physics2d::TileCollision2D>> {
    static constexpr const char* name = "haylen.TileCollision2D";
    using Storage = std::shared_ptr<lua::physics2d::ScriptedOwner<haylen::physics2d::TileCollision2D>>;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

// Installs the `TileCollision2D` class of `haylen.physics2d` and the `addTileCollision` method of worlds, which gives a map of `haylen.tiled` its static bodies.
class TileCollision2DBinding final {
  public:
    static void install(lua_State* L);

    // Adds the collision of a map with `world:addTileCollision(map, {owner})`, which follows the edits of the map before each step and ends with `remove` or its owner. Its user value is the world object, which its bodies belong to.
    static int addTileCollision(lua_State* L);

  private:
    using Scripted = ScriptedOwner<haylen::physics2d::TileCollision2D>;

    // Removes the collision when its owner ends.
    class OwnerLink final : public haylen::core::Connection::Link {
      public:
        explicit OwnerLink(std::weak_ptr<Scripted> value) noexcept : collision(std::move(value)) {}

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override;
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

      private:
        std::weak_ptr<Scripted> collision;
        bool blocked = false;
    };

    static constexpr std::array<std::string_view, 1> kOptionFields{"owner"};

    [[nodiscard]] static haylen::physics2d::TileCollision2D& check(lua_State* L);
    static int getBodies(lua_State* L);
    static int isValid(lua_State* L);
    static int update(lua_State* L);
    static int remove(lua_State* L);
};

} // namespace haylen::lua::physics2d
