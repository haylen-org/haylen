#include "core/LogBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/TypeConverter.hpp"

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

int LogBinding::open(lua_State* L) {
    const luaL_Reg functions[] = {
        {"debug", &logMessage<haylen::core::Log::Level::Debug>}, {"info", &logMessage<haylen::core::Log::Level::Info>}, {"warning", &logMessage<haylen::core::Log::Level::Warning>}, {"error", &logMessage<haylen::core::Log::Level::Error>}, {"level", &lua::Binding::function<&haylen::core::Log::getLevel>}, {"setLevel", &lua::Binding::function<&haylen::core::Log::setLevel>}, {nullptr, nullptr},
    };
    lua::Binding::newModule(L, functions);
    return 1;
}

void LogBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.log", &open);
}

} // namespace haylen::lua::core
