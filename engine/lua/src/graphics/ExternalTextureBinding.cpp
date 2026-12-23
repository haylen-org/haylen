#include "graphics/ExternalTextureBinding.hpp"

#include <lua.hpp>

#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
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

int ExternalTextureBinding::getCopiedFrameCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::ExternalTexture>(L, 1).getCopiedFrameCount());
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
        throw std::runtime_error(std::format("The external texture has no event \"{}\". Its only event is \"frame\".", event));
    }

    luaL_checktype(L, 3, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 4, {kListenerOptions}));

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
    lua::ClassBuilder<haylen::graphics::ExternalTexture>(L).property("texture", &lua::Binding::native<&getTexture>).property("width", &lua::Binding::native<&getWidth>).property("height", &lua::Binding::native<&getHeight>).property("frameCount", &lua::Binding::native<&getFrameCount>).property("copiedFrameCount", &lua::Binding::native<&getCopiedFrameCount>).property("timestamp", &lua::Binding::native<&getTimestamp>).function("on", &lua::Binding::native<&on>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::ExternalTexture>>).install();
}

} // namespace haylen::lua::graphics
