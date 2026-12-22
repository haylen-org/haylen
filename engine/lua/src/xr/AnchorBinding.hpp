#pragma once

#include <memory>

#include "haylen/lua/Type.hpp"
#include "haylen/xr/Anchor.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::xr::Anchor> {
    static constexpr const char* kName = "haylen.XrAnchor";
    using Storage = std::shared_ptr<haylen::xr::Anchor>;
};

} // namespace haylen::lua

namespace haylen::lua::xr {

// Installs the `XrAnchor` class of `haylen.xr`, a place fixed to the world that `session:addAnchor` adds or that a runtime or an extension publishes, with where it is in the frame that the app updates.
class AnchorBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int id(lua_State* L);
    static int tracked(lua_State* L);
    static int position(lua_State* L);
    static int orientation(lua_State* L);
    static int persistentId(lua_State* L);
    static int label(lua_State* L);
    static int addedByApp(lua_State* L);
    static int removed(lua_State* L);
    static int remove(lua_State* L);
};

} // namespace haylen::lua::xr
