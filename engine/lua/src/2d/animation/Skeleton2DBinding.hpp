#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::animation2d::Skeleton2D> {
    static constexpr const char* kName = "haylen.Skeleton2D";
    using Storage = std::shared_ptr<haylen::animation2d::Skeleton2D>;
};

} // namespace haylen::lua

namespace haylen::lua::animation2d {

// Installs the `Skeleton2D` class of `haylen.animation2d`, the bones, slots, skins, clips and events that every pose of a skeleton shares.
class Skeleton2DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a skeleton, which the asset loader of `.skeleton2d` files hands to Lua.
    static void push(lua_State* L, std::shared_ptr<haylen::animation2d::Skeleton2D> skeleton);

    // Creates a skeleton with `animation2d.newSkeleton(description, atlas)`.
    static int create(lua_State* L);

  private:
    // Pushes the names of the bones, slots, skins or clips of a skeleton as a list.
    template <typename Entry> static void pushNames(lua_State* L, const std::vector<Entry>& entries) {
        std::vector<std::string> names;
        names.reserve(entries.size());
        for (const Entry& entry : entries) {
            names.push_back(entry.name);
        }

        lua::Stack::push(L, names);
    }

    static int bones(lua_State* L);
    static int slots(lua_State* L);
    static int skins(lua_State* L);
    static int clips(lua_State* L);
    static int events(lua_State* L);
    static int duration(lua_State* L);
};

} // namespace haylen::lua::animation2d
