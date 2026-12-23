#pragma once

#include "haylen/3d/physics/BodyEvents3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::physics3d::BodyEvents3D> {
    static constexpr const char* kName = "haylen.BodyEvents3D";
    using Storage = haylen::physics3d::BodyEvents3D;
};

} // namespace haylen::lua

namespace haylen::lua::physics3d {

// Installs the `BodyEvents3D` class of `haylen.physics3d`, which hears what the body of a `body3d` component meets.
class BodyEvents3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds `bodyEvents` to the module table on the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // Pushes `{body, other, node}` with the fields of the contact, which an event of a sensor has none of.
    static void pushEvent(lua_State* L, const haylen::physics3d::BodyEvents3D::Event& event);

    // Returns the events of the body of a `body3d` component with `bodyEvents(component)`.
    static int create(lua_State* L);
    static int getComponent(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::physics3d
