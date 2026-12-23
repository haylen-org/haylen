#pragma once

#include <array>
#include <string_view>

#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs `graphics3d.addDebugDrawer` and the `DebugDraw3D` class of `haylen.graphics3d`, the debug drawing of a view of 3D that a drawer draws lines and shapes into in meters during its call.
class DebugDraw3DBinding final {
  public:
    // The drawing that the Lua object of a drawer reaches, which exists only during a call of the drawer.
    struct Target {
        haylen::graphics3d::DebugDraw3D* draw = nullptr;
    };

    static void install(lua_State* L);

    // The drawer of the 3D renderer that calls the Lua function at the index with the object of the drawing of a view, which reaches the drawing only during the call, while the owner at its index lives, or always for an owner index of 0.
    [[nodiscard]] static haylen::graphics3d::Renderer3D::DebugDrawer makeDrawer(lua_State* L, int function, int owner);

  private:
    static constexpr std::array<std::string_view, 2> kStyleFields{"thickness", "depthTest"};
    static constexpr std::array<std::string_view, 4> kBoxFields{"thickness", "depthTest", "rotation", "transform"};
    static constexpr std::array<std::string_view, 1> kTextFields{"size"};

    [[nodiscard]] static haylen::graphics3d::DebugDraw3D& check(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::DebugDraw3D::Style readStyle(lua_State* L, int index, lua::Table::FieldNames accepted);

    static int getWorld(lua_State* L);
    static int line(lua_State* L);
    static int box(lua_State* L);
    static int sphere(lua_State* L);
    static int circle(lua_State* L);
    static int capsule(lua_State* L);
    static int cylinder(lua_State* L);
    static int arrow(lua_State* L);
    static int text(lua_State* L);
};

} // namespace haylen::lua::graphics3d

namespace haylen::lua {

template <> struct Type<haylen::lua::graphics3d::DebugDraw3DBinding::Target> {
    static constexpr const char* kName = "haylen.DebugDraw3D";
    using Storage = haylen::lua::graphics3d::DebugDraw3DBinding::Target;
};

} // namespace haylen::lua
