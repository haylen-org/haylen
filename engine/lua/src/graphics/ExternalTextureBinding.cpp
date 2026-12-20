#include "graphics/ExternalTextureBinding.hpp"

#include <lua.hpp>

#include <memory>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::graphics {

int ExternalTextureBinding::getTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1).getTexture(lua::Runtime::getEngine(L).getGraphics()));
    return 1;
}

int ExternalTextureBinding::getWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1).getWidth());
    return 1;
}

int ExternalTextureBinding::getHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1).getHeight());
    return 1;
}

int ExternalTextureBinding::getFrameCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1).getFrameCount());
    return 1;
}

int ExternalTextureBinding::getTimestamp(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1).getTimestamp());
    return 1;
}

// Listens with `on('frame', function(timestamp), {owner})` to every frame the texture receives, and returns a connection. A listener with an owner ends with it, like the listeners of events and signals.
int ExternalTextureBinding::on(lua_State* L) {
    haylen::graphics::ExternalTexture& target = lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1);
    const std::string_view event = lua::Stack::read<std::string_view>(L, 2);
    if (event != "frame") {
        return luaL_error(L, "Unknown external texture event \"%s\". External textures report \"frame\".", std::string(event).c_str());
    }

    luaL_checktype(L, 3, LUA_TFUNCTION);
    int owner = 0;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        lua::Table::checkFields(L, 4, {kListenerOptions});
        if (lua_getfield(L, 4, "owner") != LUA_TNIL) {
            owner = lua_gettop(L);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
    }

    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime();
    auto function = std::make_shared<lua::Owners::Function>(L, 3, owner);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = target.frameReceived.connect([function, main](double timestamp) {
        lua::Runtime::runReporting(main, [&] {
            if (function->push(main)) {
                lua_pushnumber(main, timestamp);
                lua::Runtime::protectedCall(main, 1, 0);
            }
        });
    }, {.owner = lifetime});
    // clang-format on
    if (owner != 0) {
        lua::Owners::add(L, owner, connection);
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    return 1;
}

void ExternalTextureBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics::ExternalTexture>(L).property("texture", &lua::Binding::native<&getTexture>).property("width", &getWidth).property("height", &getHeight).property("frameCount", &getFrameCount).property("timestamp", &getTimestamp).function("on", &lua::Binding::native<&on>).meta("__eq", &lua::Userdata::equal<haylen::graphics::ExternalTexture>).install();
}

} // namespace haylen::lua::graphics
