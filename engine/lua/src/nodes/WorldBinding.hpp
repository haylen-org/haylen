#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Type.hpp"
#include "haylen/nodes/World.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::nodes::World> {
    static constexpr const char* kName = "haylen.World";
    using Storage = std::shared_ptr<haylen::nodes::World>;
};

} // namespace haylen::lua

namespace haylen::lua::nodes {

// Installs the `World` class of `haylen.nodes`, the world of a scene, and keeps the Lua object of each part of a world, such as its trees and its physics worlds, for as long as the world holds the part, so the listeners and the data that an object keeps last as long as its part.
class WorldBinding final {
  public:
    static void install(lua_State* L);

    // Pushes an object of the world.
    static void push(lua_State* L, std::shared_ptr<haylen::nodes::World> world);

    // Returns the world of the argument at the index, and raises an error once it was destroyed.
    [[nodiscard]] static haylen::nodes::World& check(lua_State* L, int index);

    // Pushes the object of the part of the world under the key and returns `true`, or pushes nothing and returns `false` when the world keeps none.
    static bool pushPart(lua_State* L, const haylen::nodes::World& world, std::string_view key);

    // Keeps the object at the index as the object of the part of the world under the key, until another object takes the key or the world is destroyed.
    static void keepPart(lua_State* L, haylen::nodes::World& world, std::string_view key, int index);

    // Makes a world with `newWorld({owner})`, which lives until it is destroyed or its owner ends, or the scripts of the app without one, whether or not a script holds it.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kWorldFields{"owner"};

    // The tables of the objects of the parts of the worlds of the state, by the address of their world.
    static constexpr const char* kParts = "haylen.worldParts";

    // Forgets the objects of the parts of a world that ended.
    static void forgetParts(lua_State* L, const haylen::nodes::World* world);

    static int destroy(lua_State* L);
    static int destroyed(lua_State* L);
    static int paused(lua_State* L);
};

} // namespace haylen::lua::nodes
