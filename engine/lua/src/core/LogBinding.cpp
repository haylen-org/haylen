#include "core/LogBinding.hpp"

#include <array>
#include <lua.hpp>
#include <optional>

#include <cstddef>
#include <memory>
#include <string>

#include "core/LogSinks.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "modules/LogModule.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::core {

std::string LogBinding::joinArguments(lua_State* L) {
    std::string line;
    const int count = lua_gettop(L);
    for (int index = 1; index <= count; ++index) {
        if (index > 1) {
            line.push_back('\t');
        }

        std::size_t length = 0;
        const char* text = luaL_tolstring(L, index, &length);
        line.append(text, length);
        lua_pop(L, 1);
    }

    return line;
}

template <haylen::core::Log::Level Level> int LogBinding::logMessage(lua_State* L) {
    haylen::core::Log::write(Level, joinArguments(L));
    return 0;
}

// Hears the lines of the log with `addSink(fn, {owner, level})`, where `fn(lines)` receives once in each frame the list of the lines written since, each `{level, message}`, at the level or above, `'debug'` by default.
int LogBinding::addSink(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    haylen::core::Log::Level level = haylen::core::Log::Level::Debug;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSinkFields});
    if (fields) {
        fields->read("level", level);
    }

    const int owner = lua::Owners::pushOwner(L, fields);

    lua::Owners::Listener listener{.owner = owner};
    if (owner != 0) {
        listener.lifetime = lua::Owners::getLifetime(L, owner);
    }

    listener.function = std::make_shared<lua::Owners::Function>(L, 1, owner);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    LogSinks& sinks = engine.getService<lua::ScriptPlugin>().getModule<lua::modules::LogModule>().getSinks();
    haylen::core::Connection connection = sinks.add(listener.function, level, listener.lifetime, engine.getJobs(), lua::Runtime::getMainThread(L));
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

int LogBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"debug", &lua::Binding::native<&logMessage<haylen::core::Log::Level::Debug>>},
        {"info", &lua::Binding::native<&logMessage<haylen::core::Log::Level::Info>>},
        {"warning", &lua::Binding::native<&logMessage<haylen::core::Log::Level::Warning>>},
        {"error", &lua::Binding::native<&logMessage<haylen::core::Log::Level::Error>>},
        {"level", &lua::Binding::function<&haylen::core::Log::getLevel>},
        {"setLevel", &lua::Binding::function<&haylen::core::Log::setLevel>},
        {"format", &lua::Binding::function<&haylen::core::Log::getFormat>},
        {"setFormat", &lua::Binding::function<&haylen::core::Log::setFormat>},
        {"addSink", &lua::Binding::native<&addSink>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void LogBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.log", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::core
