#pragma once

#include "haylen/3d/graphics/Pointer3D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Pointer3D> {
    static constexpr const char* kName = "haylen.Pointer3D";
    using Storage = haylen::graphics3d::Pointer3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Pointer3D` class of `haylen.graphics3d`, which hears the pointers over the nodes with a `pointer3d` component.
class Pointer3DBinding final {
  public:
    static void install(lua_State* L);

    // Returns the pointers of a `pointer3d` component with `pointer(component)`.
    static int create(lua_State* L);

  private:
    // Pushes the table of an event, whose fields of a hit stand beside its own.
    static void pushEvent(lua_State* L, const haylen::graphics3d::Pointer3D::Event& event);

    static int getComponent(lua_State* L);
    static int isHovered(lua_State* L);
    static int isPressed(lua_State* L);
    static int isDragging(lua_State* L);
    static int cancel(lua_State* L);
    static int on(lua_State* L);
};

} // namespace haylen::lua::graphics3d
