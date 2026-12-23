#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/PointData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Points3D> {
    static constexpr const char* kName = "haylen.Points3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Points3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Points3D` class of `haylen.graphics3d`, whose properties are the options that `world:addPoints` takes. Points keep their render world alive.
class Points3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds points to the render world with `world:addPoints(options)`.
    static int addPoints(lua_State* L);

    // Shows points in a `points3d` component with `graphics3d.setPointData(component, data)`.
    static int setComponentData(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 5> kDataFields{"points", "colors", "sizes", "rotations", "count"};
    static constexpr std::array<std::string_view, 7> kFields{"data", "size", "shape", "texture", "rotation", "color", "transform"};

    // The data of calls from Lua, whose storage every call reuses.
    inline static haylen::graphics3d::PointData3D scratch;

    static void readData(lua_State* L, const lua::Options& fields);

    // Copies the points of a table into the points with `points:setData(data)`, at no cost of memory once their mesh has grown.
    static int setData(lua_State* L);
};

} // namespace haylen::lua::graphics3d
