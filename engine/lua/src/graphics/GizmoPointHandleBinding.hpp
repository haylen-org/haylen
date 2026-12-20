#pragma once

#include <memory>

#include "haylen/graphics/GizmoPointHandle.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics::GizmoPointHandle> {
    static constexpr const char* kName = "haylen.GizmoPointHandle";
    using Storage = std::shared_ptr<haylen::graphics::GizmoPointHandle>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Installs the `GizmoPointHandle` class, a handle that drags a point of the world, which `gizmo:addPointHandle` adds to a gizmo for what a script edits besides the transform, such as the range of a light. Its `point` moves while the person drags it, and the script writes it back when what it edits moves.
class GizmoPointHandleBinding final {
  public:
    static void install(lua_State* L);

  private:
    static int getName(lua_State* L);
    static int getPoint(lua_State* L);
    static int setPoint(lua_State* L);
    static int getAnchor(lua_State* L);
    static int setAnchor(lua_State* L);
};

} // namespace haylen::lua::graphics
