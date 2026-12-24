#include "2d/graphics/SpriteBatch2DBinding.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"

namespace haylen::lua::graphics2d {

std::span<const haylen::graphics::Texture> SpriteBatch2DBinding::readTextures(lua_State* L, int index, Textures& textures) {
    if (lua_type(L, index) != LUA_TTABLE) {
        textures[0] = lua::Stack::read<haylen::graphics::Texture>(L, index);
        return std::span(textures).first(1);
    }

    const int table = lua_absindex(L, index);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, table));
    haylen::graphics2d::SpriteBatch2D::checkTextureCount(count);

    for (std::size_t texture = 0; texture < count; ++texture) {
        lua_rawgeti(L, table, static_cast<lua_Integer>(texture + 1));
        textures[texture] = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        lua_pop(L, 1);
    }

    return std::span(textures).first(count);
}

// The data holds up to four numbers, and the numbers it leaves out keep those of the base.
std::optional<haylen::graphics2d::SpriteData2D> SpriteBatch2DBinding::readSpriteData(lua_State* L, int index, std::size_t textureCount, haylen::graphics2d::SpriteData2D base) {
    const int table = lua_absindex(L, index);
    const int texture = lua_getfield(L, table, "texture");
    const int values = lua_getfield(L, table, "data");
    if (texture == LUA_TNIL && values == LUA_TNIL) {
        lua_pop(L, 2);
        return std::nullopt;
    }

    if (texture != LUA_TNIL) {
        const lua_Integer number = lua::ValueCheck::readInteger(L, -2);
        if (number < 1 || static_cast<std::size_t>(number) > textureCount) {
            const std::string held = textureCount == 1 ? std::string("1 texture") : std::format("{} textures", textureCount);
            throw std::invalid_argument(std::format("A sprite draws from the texture {} of its batch, which has {}.", number, held));
        }

        base.texture = static_cast<std::uint8_t>(number - 1);
    }

    if (values != LUA_TNIL) {
        lua::Table::requireType(L, "data", LUA_TTABLE);
        const auto count = static_cast<std::size_t>(lua_rawlen(L, -1));
        if (count > base.values.size()) {
            throw std::invalid_argument(std::format("The data of a sprite holds up to 4 numbers, and this one has {}.", count));
        }

        for (std::size_t value = 0; value < count; ++value) {
            lua_rawgeti(L, -1, static_cast<lua_Integer>(value + 1));
            base.values[value] = lua::Stack::read<float>(L, -1);
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 2);
    return base;
}

haylen::graphics2d::SpriteLayout2D SpriteBatch2DBinding::readLayout(lua_State* L, int index, const haylen::graphics2d::SpriteInstance2D& sprite, const haylen::graphics2d::SpriteData2D& data) {
    lua::Stack::readInto(L, index, layoutFields);
    return haylen::graphics2d::SpriteLayout2D(layoutFields, sprite, data);
}

void SpriteBatch2DBinding::pushSpriteInstance(lua_State* L, const haylen::graphics2d::SpriteInstance2D& sprite, const haylen::graphics2d::PartColors2D& colors, const haylen::graphics2d::SpriteData2D& data) {
    lua_createtable(L, 0, 16);
    lua::Stack::push(L, sprite.position.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, sprite.position.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, sprite.size.x);
    lua_setfield(L, -2, "width");
    lua::Stack::push(L, sprite.size.y);
    lua_setfield(L, -2, "height");
    lua::Stack::push(L, sprite.source);
    lua_setfield(L, -2, "source");
    lua::Stack::push(L, sprite.pivot.x);
    lua_setfield(L, -2, "pivotX");
    lua::Stack::push(L, sprite.pivot.y);
    lua_setfield(L, -2, "pivotY");
    lua::Stack::push(L, sprite.rotation);
    lua_setfield(L, -2, "rotation");
    lua::Stack::push(L, sprite.tilt);
    lua_setfield(L, -2, "tilt");
    lua::Stack::push(L, sprite.color);
    lua_setfield(L, -2, "color");
    lua::Stack::push(L, sprite.flash);
    lua_setfield(L, -2, "flash");
    lua::Stack::push(L, sprite.flip.horizontal);
    lua_setfield(L, -2, "flipHorizontal");
    lua::Stack::push(L, sprite.flip.vertical);
    lua_setfield(L, -2, "flipVertical");
    lua::Stack::push(L, sprite.flip.diagonal);
    lua_setfield(L, -2, "flipDiagonal");
    lua::Stack::push(L, colors);
    lua_setfield(L, -2, "partColors");
    lua::Stack::push(L, static_cast<int>(data.texture) + 1);
    lua_setfield(L, -2, "texture");
    lua::Stack::push(L, std::vector<float>(data.values.begin(), data.values.end()));
    lua_setfield(L, -2, "data");
}

std::optional<haylen::graphics2d::PartColors2D> SpriteBatch2DBinding::readPartColors(lua_State* L, int table) {
    std::optional<haylen::graphics2d::PartColors2D> colors;
    if (lua_getfield(L, table, "partColors") != LUA_TNIL) {
        colors = lua::Stack::read<haylen::graphics2d::PartColors2D>(L, -1);
    }

    lua_pop(L, 1);
    return colors;
}

std::size_t SpriteBatch2DBinding::checkIndex(lua_State* L, int index, const haylen::graphics2d::SpriteBatch2D& batch) {
    const lua_Integer value = luaL_checkinteger(L, index);
    luaL_argcheck(L, value >= 1 && static_cast<std::size_t>(value) <= batch.size(), index, "sprite index out of range");
    return static_cast<std::size_t>(value - 1);
}

std::span<const std::uint32_t> SpriteBatch2DBinding::readRemoved(lua_State* L, int index, std::size_t count) {
    removedSprites.clear();
    if (!lua_istable(L, index)) {
        addRemoved(L, index, luaL_checkinteger(L, index), count);
        return removedSprites;
    }

    const lua_Integer size = luaL_len(L, index);
    for (lua_Integer place = 1; place <= size; ++place) {
        lua_geti(L, index, place);
        addRemoved(L, index, lua_tointeger(L, -1), count);
        lua_pop(L, 1);
    }

    std::ranges::sort(removedSprites);
    luaL_argcheck(L, std::ranges::adjacent_find(removedSprites) == removedSprites.end(), index, "a sprite comes twice");
    return removedSprites;
}

void SpriteBatch2DBinding::addRemoved(lua_State* L, int index, std::int64_t sprite, std::size_t count) {
    luaL_argcheck(L, sprite >= 1 && static_cast<std::size_t>(sprite) <= count, index, "sprite index out of range");
    removedSprites.push_back(static_cast<std::uint32_t>(sprite - 1));
}

std::size_t SpriteBatch2DBinding::checkFirst(lua_State* L, int index) {
    const lua_Integer first = luaL_optinteger(L, index, 1);
    luaL_argcheck(L, first >= 1, index, "sprites are numbered from one");
    return static_cast<std::size_t>(first - 1);
}

// A sprite without a size takes the size of the texture it draws from. The whole table reads before the batch changes, so a table that fails leaves the batch as it was.
int SpriteBatch2DBinding::add(lua_State* L) {
    haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const std::optional<haylen::graphics2d::SpriteData2D> data = readSpriteData(L, 2, batch.getTextures().size());
    const haylen::graphics::Texture& texture = batch.getTextures()[data ? data->texture : 0];
    const haylen::graphics2d::SpriteInstance2D sprite = lua::TypeConverter2D::readSpriteInstance(L, 2, texture, {}, {kPartColorFields, kDataFields});
    const std::optional<haylen::graphics2d::PartColors2D> colors = readPartColors(L, 2);

    const std::size_t index = batch.add(sprite);
    if (colors) {
        batch.setPartColors(index, *colors);
    }

    if (data) {
        batch.setData(index, *data);
    }

    lua::Stack::push(L, index + 1);
    return 1;
}

int SpriteBatch2DBinding::set(lua_State* L) {
    haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    const std::size_t index = checkIndex(L, 2, batch);
    luaL_checktype(L, 3, LUA_TTABLE);
    const std::optional<haylen::graphics2d::SpriteData2D> data = readSpriteData(L, 3, batch.getTextures().size(), batch.getData(index));
    const haylen::graphics::Texture& texture = batch.getTextures()[data ? data->texture : batch.getData(index).texture];
    const haylen::graphics2d::SpriteInstance2D sprite = lua::TypeConverter2D::readSpriteInstance(L, 3, texture, batch.get(index), {kPartColorFields, kDataFields});
    const std::optional<haylen::graphics2d::PartColors2D> colors = readPartColors(L, 3);

    batch.set(index, sprite);
    if (colors) {
        batch.setPartColors(index, *colors);
    }

    if (data) {
        batch.setData(index, *data);
    }

    return 0;
}

int SpriteBatch2DBinding::get(lua_State* L) {
    const haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    const std::size_t index = checkIndex(L, 2, batch);
    pushSpriteInstance(L, batch.get(index), batch.getPartColors(index), batch.getData(index));
    return 1;
}

int SpriteBatch2DBinding::reserve(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1).reserve(lua::Stack::read<std::size_t>(L, 2));
    return 0;
}

// Sets the number of sprites with `resize(count[, sprite])`, where new sprites copy the sprite table.
int SpriteBatch2DBinding::resize(lua_State* L) {
    haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    const lua_Integer count = luaL_checkinteger(L, 2);
    luaL_argcheck(L, count >= 0, 2, "the count cannot be negative");
    haylen::graphics2d::SpriteInstance2D sprite{.size = batch.getTexture().getSize()};
    if (!lua_isnoneornil(L, 3)) {
        sprite = lua::TypeConverter2D::readSpriteInstance(L, 3, batch.getTexture());
    }

    batch.resize(static_cast<std::size_t>(count), sprite);
    return 0;
}

// Copies the fields a buffer holds into the sprites with `writeFields(buffer, {'x', 'y', ...}[, first])`.
int SpriteBatch2DBinding::writeFields(lua_State* L) {
    haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    const haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2);
    const haylen::graphics2d::SpriteLayout2D layout = readLayout(L, 3);
    batch.writeFields(buffer.getValues(), layout, checkFirst(L, 4));
    return 0;
}

// Copies the fields of the sprites into a buffer with `readFields(buffer, {'x', 'y', ...}[, first])`.
int SpriteBatch2DBinding::readFields(lua_State* L) {
    const haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    haylen::core::FloatBuffer& buffer = lua::Userdata::check<haylen::core::FloatBuffer>(L, 2);
    const haylen::graphics2d::SpriteLayout2D layout = readLayout(L, 3);
    batch.readFields(buffer.getValues(), layout, checkFirst(L, 4));
    return 0;
}

int SpriteBatch2DBinding::remove(lua_State* L) {
    haylen::graphics2d::SpriteBatch2D& batch = lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1);
    batch.remove(readRemoved(L, 2, batch.size()));
    return 0;
}

int SpriteBatch2DBinding::clear(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1).clear();
    return 0;
}

int SpriteBatch2DBinding::size(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1).size());
    return 1;
}

int SpriteBatch2DBinding::draw(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1).draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), lua::TypeConverter2D::readDrawOrder(L, 2));
    return 0;
}

int SpriteBatch2DBinding::bake(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::SpriteBatch2D>(L, 1).bake(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>()));
    return 1;
}

std::size_t SpriteBatch2DBinding::staticSize(const haylen::graphics2d::StaticSpriteBatch2D& batch) {
    return batch.size();
}

haylen::math::Rect2D SpriteBatch2DBinding::staticBounds(const haylen::graphics2d::StaticSpriteBatch2D& batch) {
    return batch.getBounds();
}

haylen::graphics::Texture SpriteBatch2DBinding::staticTexture(const haylen::graphics2d::StaticSpriteBatch2D& batch) {
    return batch.getTexture();
}

void SpriteBatch2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::StaticSpriteBatch2D>(L).function("size", &lua::Binding::function<&staticSize>).function("bounds", &lua::Binding::function<&staticBounds>).function("texture", &lua::Binding::function<&staticTexture>).install();
    lua::ClassBuilder<haylen::graphics2d::SpriteBatch2D>(L).function("add", &lua::Binding::native<&add>).function("set", &lua::Binding::native<&set>).function("get", &lua::Binding::native<&get>).function("reserve", &lua::Binding::native<&reserve>).function("resize", &lua::Binding::native<&resize>).function("writeFields", &lua::Binding::native<&writeFields>).function("readFields", &lua::Binding::native<&readFields>).function("remove", &lua::Binding::native<&remove>).function("clear", &lua::Binding::native<&clear>).function("size", &lua::Binding::native<&size>).function("draw", &lua::Binding::native<&draw>).function("bake", &lua::Binding::native<&bake>).install();
}

} // namespace haylen::lua::graphics2d
