#include "2d/graphics/TileMapRenderer2DBinding.hpp"

#include <lua.hpp>

#include <string_view>

#include "2d/tiled/Tiled2DBinding.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace haylen::lua::graphics2d {

int TileMapRenderer2DBinding::create(lua_State* L) {
    const std::shared_ptr<haylen::tiled::Map2D>& map = lua::Userdata::checkShared<haylen::tiled::Map2D>(L, 1);
    lua::Userdata::emplace<haylen::graphics2d::TileMapRenderer2D>(L, std::make_shared<haylen::graphics2d::TileMapRenderer2D>(map, lua::Runtime::getEngine(L).getService<haylen::text::FontLibrary>().getDefaultFamily()));
    return 1;
}

haylen::graphics2d::TileMapRenderer2D& TileMapRenderer2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::graphics2d::TileMapRenderer2D>(L, 1);
}

haylen::graphics2d::TileMapRenderer2D& TileMapRenderer2DBinding::checkDrawn(lua_State* L) {
    haylen::graphics2d::TileMapRenderer2D& renderer = check(L);
    renderer.setFont(lua::Runtime::getEngine(L).getService<haylen::text::FontLibrary>().getDefaultFamily());
    return renderer;
}

// Parallax follows the point the camera shows, and culling uses the area where the active canvas shows the map, which covers a render target canvas and a transform around the draw too.
haylen::graphics2d::TileMapRenderer2D::View TileMapRenderer2DBinding::readView(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return {};
    }

    return {.center = lua::Userdata::check<haylen::graphics2d::Camera2D>(L, index).getRenderPosition(), .visible = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().getDrawBounds()};
}

// Reads the options of the order of a draw with `x`, `y` and `ySort`, where `x` and `y` place the map origin in the world.
haylen::graphics2d::TileMapRenderer2D::DrawOptions TileMapRenderer2DBinding::readDrawOptions(lua_State* L, int index) {
    haylen::graphics2d::TileMapRenderer2D::DrawOptions options{.order = lua::TypeConverter2D::readDrawOrder(L, index, {kDrawFields})};
    if (!lua_isnoneornil(L, index)) {
        // clang-format off
        lua::Table::readFields(L, index, kDrawFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &options](std::string_view key) {
            if (key == "x") {
                lua::Table::readValue(L, key, options.offset.x);
            } else if (key == "y") {
                lua::Table::readValue(L, key, options.offset.y);
            } else {
                lua::Table::readValue(L, key, options.ySort);
            }
        });
        // clang-format on
    }

    return options;
}

int TileMapRenderer2DBinding::update(lua_State* L) {
    check(L).update(lua::Stack::read<float>(L, 2));
    return 0;
}

int TileMapRenderer2DBinding::draw(lua_State* L) {
    checkDrawn(L).draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), readView(L, 2), readDrawOptions(L, 3));
    return 0;
}

int TileMapRenderer2DBinding::drawLayer(lua_State* L) {
    checkDrawn(L).drawLayer(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), lua::Stack::read<std::string_view>(L, 2), readView(L, 3), readDrawOptions(L, 4));
    return 0;
}

void TileMapRenderer2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::TileMapRenderer2D>(L).function("update", &lua::Binding::native<&update>).function("draw", &lua::Binding::native<&draw>).function("drawLayer", &lua::Binding::native<&drawLayer>).install();
}

} // namespace haylen::lua::graphics2d
