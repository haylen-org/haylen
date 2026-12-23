#pragma once

#include "haylen/2d/physics/BodyEvents2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::physics2d::BodyEvents2D> {
    static constexpr const char* kName = "haylen.BodyEvents2D";
    using Storage = haylen::physics2d::BodyEvents2D;
};

} // namespace haylen::lua

namespace haylen::lua::physics2d {

// Installs the `BodyEvents2D` class of `haylen.physics2d`, which hears what the body of a `body2d` component meets.
class BodyEvents2DBinding final {
  public:
    static void install(lua_State* L);

    // Adds `bodyEvents` to the module table on the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // Pushes `{body, other, node}` with the fields of the contact, which an event of a sensor has none of.
    static void pushEvent(lua_State* L, const haylen::physics2d::BodyEvents2D::Event& event);

    // Returns the events of the body of a `body2d` component with `bodyEvents(component)`.
    static int create(lua_State* L);
    static int getComponent(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::physics2d
