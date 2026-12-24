#include "2d/graphics/PixelCanvas2DBinding.hpp"

#include <lua.hpp>

#include "2d/graphics/Graphics2DBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics2d {

int PixelCanvas2DBinding::create(lua_State* L) {
    haylen::graphics2d::PixelCanvas2D::Options options;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kOptionFields});
        fields.read("smooth", options.smooth);
    }

    lua::Userdata::emplace<haylen::graphics2d::PixelCanvas2D>(L, std::make_shared<haylen::graphics2d::PixelCanvas2D>(lua::Runtime::getEngine(L).getGraphics(), lua::Stack::read<int>(L, 1), lua::Stack::read<int>(L, 2), options));
    return 1;
}

// Begins with `begin(camera, canvasOptions)`, which takes the options of `graphics2d.beginTarget`.
int PixelCanvas2DBinding::begin(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::PixelCanvas2D>(L, 1).begin(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 2), Graphics2DBinding::readCanvasOptions(L, 3));
    return 0;
}

// Draws with `draw(x, y, width, height, order)` into the open canvas.
int PixelCanvas2DBinding::draw(lua_State* L) {
    const haylen::graphics2d::PixelCanvas2D& canvas = lua::Userdata::check<haylen::graphics2d::PixelCanvas2D>(L, 1);
    const haylen::math::Rect2D area{lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4), lua::Stack::read<float>(L, 5)};
    canvas.draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), area, lua::TypeConverter2D::readDrawOrder(L, 6));
    return 0;
}

int PixelCanvas2DBinding::fraction(lua_State* L) {
    const haylen::math::Vec2 value = lua::Userdata::check<haylen::graphics2d::PixelCanvas2D>(L, 1).getFraction();
    lua::Stack::push(L, value.x);
    lua::Stack::push(L, value.y);
    return 2;
}

int PixelCanvas2DBinding::width(lua_State* L) {
    lua::Stack::push(L, static_cast<int>(lua::Userdata::check<haylen::graphics2d::PixelCanvas2D>(L, 1).getSize().x));
    return 1;
}

int PixelCanvas2DBinding::height(lua_State* L) {
    lua::Stack::push(L, static_cast<int>(lua::Userdata::check<haylen::graphics2d::PixelCanvas2D>(L, 1).getSize().y));
    return 1;
}

int PixelCanvas2DBinding::texture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::PixelCanvas2D>(L, 1).getTarget().getTexture());
    return 1;
}

void PixelCanvas2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::PixelCanvas2D>(L).function("begin", &lua::Binding::native<&begin>).function("draw", &lua::Binding::native<&draw>).function("fraction", &lua::Binding::native<&fraction>).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("texture", &lua::Binding::native<&texture>).install();
}

} // namespace haylen::lua::graphics2d
