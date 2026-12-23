#include "debug/TexturesBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureDisplay.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::debug {

// Returns `{texture, name, memory}` for every texture that lives on the GPU, in the order they were made, where a texture made at run time has no name.
int TexturesBinding::textures(lua_State* L) {
    std::vector<haylen::graphics::Texture> living;
    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().readTextures(living);
    lua_createtable(L, static_cast<int>(living.size()), 0);
    for (std::size_t index = 0; index < living.size(); ++index) {
        const haylen::graphics::Texture& texture = living[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, texture);
        lua_setfield(L, -2, "texture");
        lua_pushinteger(L, static_cast<lua_Integer>(texture.getResource()->getBytes()));
        lua_setfield(L, -2, "memory");
        if (!texture.getLabel().empty()) {
            lua::Stack::push(L, texture.getLabel());
            lua_setfield(L, -2, "name");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Shows a texture in the texture window with `showTexture(texture, {mipLevel, layer, channels, low, high})`.
int TexturesBinding::showTexture(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    haylen::graphics::TextureDisplay display;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kDisplayFields})) {
        fields->read("mipLevel", display.place.mipLevel);
        fields->read("layer", display.place.layer);
        fields->read("channels", display.channels);
        fields->read("low", display.low);
        fields->read("high", display.high);
    }

    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().showTexture(texture, display);
    return 0;
}

int TexturesBinding::setTexturesVisible(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().setTexturesVisible(lua::Stack::read<bool>(L, 1));
    return 0;
}

int TexturesBinding::texturesVisible(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::debug::DebugPlugin>().isTexturesVisible());
    return 1;
}

void TexturesBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"textures", &lua::Binding::native<&textures>},
        {"showTexture", &lua::Binding::native<&showTexture>},
        {"setTexturesVisible", &lua::Binding::native<&setTexturesVisible>},
        {"texturesVisible", &lua::Binding::native<&texturesVisible>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::debug
