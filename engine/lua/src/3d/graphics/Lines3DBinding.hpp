#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/3d/graphics/LineData3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::Lines3D> {
    static constexpr const char* kName = "haylen.Lines3D";
    using Storage = std::shared_ptr<haylen::graphics3d::Lines3D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `Lines3D` class of `haylen.graphics3d`, whose properties are the options that `world:addLines` takes. Lines keep their render world alive.
class Lines3DBinding final {
  public:
    static void install(lua_State* L);

    // Adds lines to the render world with `world:addLines(options)`.
    static int addLines(lua_State* L);

    // Shows points in a `lines3d` component with `graphics3d.setLineData(component, data)`.
    static int setComponentData(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 7> kDataFields{"points", "colors", "widths", "starts", "closed", "segments", "count"};
    static constexpr std::array<std::string_view, 9> kFields{"data", "width", "join", "cap", "miterLimit", "dashes", "dashOffset", "color", "transform"};

    // The data of calls from Lua, whose storage every call reuses.
    inline static haylen::graphics3d::LineData3D scratch;

    // Reads the points of a table into `scratch`, whose starts Lua counts from 1.
    static void readData(lua_State* L, const lua::Options& fields);

    // Copies the points of a table into the lines with `lines:setData(data)`, at no cost of memory once their mesh has grown.
    static int setData(lua_State* L);
    static int getDashOffset(lua_State* L);
    static int setDashOffset(lua_State* L);
};

} // namespace haylen::lua::graphics3d
