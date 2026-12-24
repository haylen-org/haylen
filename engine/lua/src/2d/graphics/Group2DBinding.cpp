#include "2d/graphics/Group2DBinding.hpp"

#include <lua.hpp>

#include <new>
#include <stdexcept>
#include <string_view>

#include "2d/graphics/Filter2DBinding.hpp"
#include "graphics/ImageBinding.hpp"

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics2d {

// Begins with `beginGroup({opacity, dither, filter, mask, layer, ...})`, whose table also takes the keys of the draw order of the image.
int Group2DBinding::beginGroup(lua_State* L) {
    haylen::graphics2d::Renderer2D::GroupOptions options;
    if (!lua_isnoneornil(L, 1)) {
        options.order = lua::TypeConverter2D::readDrawOrder(L, 1, {kGroupFields});
        // clang-format off
        lua::Table::readFields(L, 1, kGroupFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &options](std::string_view key) {
            if (key == "opacity") {
                lua::Table::readValue(L, key, options.opacity);
            } else if (key == "dither") {
                lua::Table::readValue(L, key, options.dither);
            } else if (key == "filter") {
                options.filter = Filter2DBinding::read(L, "filter");
            } else {
                readMask(L, options.mask.emplace());
            }
        });
        // clang-format on
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().beginGroup(options);
    return 0;
}

// A mask is `{area, gradient, image, mode}`, with a gradient table of `graphics.Image:fillGradient` or a texture.
void Group2DBinding::readMask(lua_State* L, haylen::graphics2d::Renderer2D::GroupMask& mask) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The option \"mask\" of a group takes a table, such as {area = rect, gradient = {colors = {'#FFFFFFFF', '#00FFFFFF'}}}.");
    }

    // clang-format off
    lua::Table::readFields(L, -1, kMaskOptionFields, {}, [L, &mask](std::string_view key) {
        if (key == "area") {
            lua::Table::readValue(L, key, mask.area);
        } else if (key == "gradient") {
            mask.gradient = lua::graphics::ImageBinding::readGradient(L, lua_absindex(L, -1));
        } else if (key == "image") {
            mask.image = lua::Stack::read<haylen::graphics::Texture>(L, -1);
        } else if (key == "mode") {
            lua::Table::readValue(L, key, mask.mode);
        }
    });
    // clang-format on
}

int Group2DBinding::endGroup(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().endGroup();
    return 0;
}

// Takes the options and the closer of the mask, which opens with it.
int Group2DBinding::beginMask(lua_State* L) {
    haylen::graphics2d::Renderer2D::MaskOptions options;
    if (!lua_isnoneornil(L, 1)) {
        options.order = lua::TypeConverter2D::readDrawOrder(L, 1, {kMaskFields});
        // clang-format off
        lua::Table::readFields(L, 1, kMaskFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &options](std::string_view key) {
            if (key == "mode") {
                lua::Table::readValue(L, key, options.mode);
            } else {
                lua::Table::readValue(L, key, options.dither);
            }
        });
        // clang-format on
    }

    auto& closer = *static_cast<MaskCloser*>(lua_touserdata(L, 2));
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    closer.outside = renderer.getOpenGroupCount();
    renderer.pushMask(options);
    closer.shapeOpen = true;
    return 0;
}

// Takes the closer of the mask, whose shape leaves nothing open besides the mask itself.
int Group2DBinding::endMaskShape(lua_State* L) {
    auto& closer = *static_cast<MaskCloser*>(lua_touserdata(L, 1));
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    if (renderer.getOpenGroupCount() != closer.outside + 1) {
        throw std::logic_error("The function that draws the shape of a mask must stay in its canvas and end every group and mask that it begins.");
    }

    renderer.endMaskShape();
    closer.shapeOpen = false;
    return 0;
}

// The error of a shape function goes on with its whole stack, and the closer ends the mask while the error unwinds, with the groups that the function left open.
int Group2DBinding::pushMask(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    lua_settop(L, 2);
    pushCloser(L);
    lua_toclose(L, 3);

    lua_pushcfunction(L, &lua::Binding::native<&beginMask>);
    lua_pushvalue(L, 2);
    lua_pushvalue(L, 3);
    lua_call(L, 2, 0);

    lua_pushvalue(L, 1);
    lua_call(L, 0, 0);

    lua_pushcfunction(L, &lua::Binding::native<&endMaskShape>);
    lua_pushvalue(L, 3);
    lua_call(L, 1, 0);
    return 0;
}

// Pushes a closer that no running `pushMask` holds, which the registry keeps, so masks allocate nothing once their nesting has been reached.
void Group2DBinding::pushCloser(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kClosersKey) != LUA_TTABLE) {
        lua_pop(L, 1);
        lua_newtable(L);
        lua_createtable(L, 0, 1);
        lua_pushcfunction(L, &lua::Binding::native<&closeMask>);
        lua_setfield(L, -2, "__close");
        lua_setfield(L, -2, "metatable");
        lua_pushvalue(L, -1);
        lua_setfield(L, LUA_REGISTRYINDEX, kClosersKey);
    }

    const int closers = lua_gettop(L);

    for (lua_Integer level = 1;; ++level) {
        if (lua_rawgeti(L, closers, level) == LUA_TNIL) {
            lua_pop(L, 1);
            new (lua_newuserdatauv(L, sizeof(MaskCloser), 0)) MaskCloser{};
            lua_getfield(L, closers, "metatable");
            lua_setmetatable(L, -2);
            lua_pushvalue(L, -1);
            lua_rawseti(L, closers, level);
        }

        auto& closer = *static_cast<MaskCloser*>(lua_touserdata(L, -1));
        if (!closer.busy) {
            closer.busy = true;
            lua_remove(L, closers);
            return;
        }

        lua_pop(L, 1);
    }
}

// Frees the closer once its `pushMask` returns or its error unwinds, and in the second case ends the mask of the shape function that failed, whose content stays empty.
int Group2DBinding::closeMask(lua_State* L) {
    auto& closer = *static_cast<MaskCloser*>(lua_touserdata(L, 1));
    closer.busy = false;
    if (!closer.shapeOpen) {
        return 0;
    }

    closer.shapeOpen = false;
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    renderer.closeGroups(closer.outside);
    return 0;
}

int Group2DBinding::popMask(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().popMask();
    return 0;
}

} // namespace haylen::lua::graphics2d
