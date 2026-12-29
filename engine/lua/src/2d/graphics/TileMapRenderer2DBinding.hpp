#pragma once

#include <array>
#include <memory>
#include <string_view>

#include "haylen/2d/graphics/TileMapRenderer2D.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics2d::TileMapRenderer2D> {
    static constexpr const char* kName = "haylen.TileMapRenderer2D";
    using Storage = std::shared_ptr<haylen::graphics2d::TileMapRenderer2D>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics2d {

// Installs the `TileMapRenderer2D` class of `haylen.graphics2d`, which draws a map of `haylen.tiled` and follows its edits.
class TileMapRenderer2DBinding final {
  public:
    static void install(lua_State* L);

    // Creates a renderer of a map with `graphics2d.newTileMapRenderer(map)`, which draws the text objects of the map with the family `default`.
    static int create(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 3> kDrawFields{"x", "y", "ySort"};

    [[nodiscard]] static haylen::graphics2d::TileMapRenderer2D& check(lua_State* L);

    // Returns the renderer with the family `default` of the font library, which the app may have replaced since the last draw.
    [[nodiscard]] static haylen::graphics2d::TileMapRenderer2D& checkDrawn(lua_State* L);
    [[nodiscard]] static haylen::graphics2d::TileMapRenderer2D::View readView(lua_State* L, int index);
    [[nodiscard]] static haylen::graphics2d::TileMapRenderer2D::DrawOptions readDrawOptions(lua_State* L, int index);
    static int update(lua_State* L);
    static int draw(lua_State* L);
    static int drawLayer(lua_State* L);
};

} // namespace haylen::lua::graphics2d
