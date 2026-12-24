#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::navigation2d::SourceGeometry2D> {
    static constexpr const char* kName = "haylen.SourceGeometry2D";
    using Storage = std::shared_ptr<haylen::navigation2d::SourceGeometry2D>;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

// Installs the `SourceGeometry2D` class, the world that a navigation mesh of 2D builds from, with its polygons, shapes and links.
class SourceGeometry2DBinding final {
  public:
    static constexpr std::array<std::string_view, 1> kAreaField{"area"};
    static constexpr std::array<std::string_view, 2> kBoxFields{"rotation", "area"};

    static void install(lua_State* L);

    // Creates an empty geometry with `newSourceGeometry()`.
    static int create(lua_State* L);

  private:
    [[nodiscard]] static haylen::navigation2d::SourceGeometry2D& check(lua_State* L);
    [[nodiscard]] static std::string readArea(lua_State* L, int index);

    static int addPolygon(lua_State* L);
    static int addBox(lua_State* L);
    static int addCircle(lua_State* L);
    static int addLink(lua_State* L);
    static int areas(lua_State* L);
    static int bounds(lua_State* L);
    static int polygonCount(lua_State* L);
    static int polygons(lua_State* L);
    static int links(lua_State* L);
};

} // namespace haylen::lua::navigation2d
