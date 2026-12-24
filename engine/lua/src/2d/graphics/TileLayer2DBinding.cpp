#include "2d/graphics/TileLayer2DBinding.hpp"

#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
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

int TileLayer2DBinding::create(lua_State* L) {
    std::vector<haylen::graphics::Texture> textures;
    if (lua::Userdata::test<haylen::graphics::Texture>(L, 1) != nullptr) {
        textures.push_back(lua::Stack::read<haylen::graphics::Texture>(L, 1));
    } else {
        textures = lua::Stack::read<std::vector<haylen::graphics::Texture>>(L, 1);
    }

    haylen::graphics2d::TileLayer2D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kOptionFields});
        fields.read("cellWidth", options.cellSize.x);
        fields.read("cellHeight", options.cellSize.y);
        fields.read("chunkSize", options.chunkSize);
    }

    lua::Userdata::emplace<haylen::graphics2d::TileLayer2D>(L, std::make_shared<haylen::graphics2d::TileLayer2D>(std::move(textures), options));
    return 1;
}

haylen::graphics2d::TileLayer2D& TileLayer2DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::graphics2d::TileLayer2D>(L, 1);
}

// Defines a frame with `defineFrame(id, {texture = 1, source = rect, offsetX = 0, offsetY = 0, width, height})`.
int TileLayer2DBinding::defineFrame(lua_State* L) {
    haylen::graphics2d::TileLayer2D& layer = check(L);
    const auto id = lua::Stack::read<int>(L, 2);
    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kFrameFields});
    lua_Integer texture = 1;
    haylen::graphics2d::TileLayer2D::Frame frame;
    fields.read("texture", texture);
    luaL_argcheck(L, texture >= 1, 3, "textures are numbered from one");
    frame.texture = static_cast<std::size_t>(texture - 1);
    fields.read("source", frame.source);
    fields.read("offsetX", frame.offset.x);
    fields.read("offsetY", frame.offset.y);
    fields.read("width", frame.size.x);
    fields.read("height", frame.size.y);
    layer.defineFrame(id, frame);
    return 0;
}

int TileLayer2DBinding::setCell(lua_State* L) {
    check(L).setCell(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4));
    return 0;
}

int TileLayer2DBinding::setCells(lua_State* L) {
    const haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 5);
    check(L).setCells(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), buffer.getValues());
    return 0;
}

int TileLayer2DBinding::cell(lua_State* L) {
    lua_pushinteger(L, check(L).getCell(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

int TileLayer2DBinding::clear(lua_State* L) {
    check(L).clear();
    return 0;
}

// Draws with `draw(order, offsetX, offsetY)`.
int TileLayer2DBinding::draw(lua_State* L) {
    haylen::graphics2d::TileLayer2D& layer = check(L);
    const haylen::graphics2d::DrawOrder2D order = lua::TypeConverter2D::readDrawOrder(L, 2);
    const haylen::math::Vec2 offset{lua::Converter<float>::readOr(L, 3, 0.0), lua::Converter<float>::readOr(L, 4, 0.0)};
    layer.draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), order, offset);
    return 0;
}

int TileLayer2DBinding::chunkCount(lua_State* L) {
    lua::Stack::push(L, check(L).getChunkCount());
    return 1;
}

int TileLayer2DBinding::batchCount(lua_State* L) {
    lua::Stack::push(L, check(L).getBatchCount());
    return 1;
}

void TileLayer2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::TileLayer2D>(L).function("defineFrame", &lua::Binding::native<&defineFrame>).function("setCell", &lua::Binding::native<&setCell>).function("setCells", &lua::Binding::native<&setCells>).function("cell", &lua::Binding::native<&cell>).function("clear", &lua::Binding::native<&clear>).function("draw", &lua::Binding::native<&draw>).property("chunkCount", &lua::Binding::native<&chunkCount>).property("batchCount", &lua::Binding::native<&batchCount>).install();
}

} // namespace haylen::lua::graphics2d
