#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/ViewGizmo3D.hpp"
#include "haylen/lua/Userdata.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::ViewGizmo3D> {
    static constexpr const char* kName = "haylen.ViewGizmo3D";
    using Storage = std::shared_ptr<haylen::graphics3d::ViewGizmo3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `ViewGizmo3D` class of `haylen.graphics3d`, the axes in a corner of the view of a camera that show how it turns and name the axis under a tap, which an orbit control turns to with `lookFrom`.
class ViewGizmo3DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a view gizmo with `newViewGizmo([options])`, whose options are its `corner`, `size`, `margin` and `touchReach`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"corner", "size", "margin", "touchReach"};
    static constexpr std::array<std::string_view, 2> kPickFields{"touch", "destination"};

    static int render(lua_State* L);
    static int axes(lua_State* L);
    static int pick(lua_State* L);
};

} // namespace haylen::lua::graphics3d
