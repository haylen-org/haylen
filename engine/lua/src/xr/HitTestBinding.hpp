#pragma once

#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/xr/HitTest.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::xr::HitTest> {
    static constexpr const char* kName = "haylen.XrHitTest";
    using Storage = std::shared_ptr<haylen::xr::HitTest>;
};

} // namespace haylen::lua

namespace haylen::lua::xr {

// Installs the `XrHitTest` class of `haylen.xr`, a ray that `session:addHitTest` casts into the world around the person in every frame, with the places where it meets the world in the frame that the app updates.
class HitTestBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int space(lua_State* L);
    static int origin(lua_State* L);
    static int direction(lua_State* L);
    static int kinds(lua_State* L);
    static int hits(lua_State* L);
    static int removed(lua_State* L);
    static int remove(lua_State* L);
};

} // namespace haylen::lua::xr
