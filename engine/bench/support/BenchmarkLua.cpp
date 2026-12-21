#include "support/BenchmarkLua.hpp"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <vector>

#include <lua.hpp>

#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

bool BenchmarkLua::run(lua_State* L, const char* source) {
    if (luaL_dostring(L, source) == LUA_OK) {
        return true;
    }

    std::fprintf(stderr, "%s\n", lua_tostring(L, -1));
    lua_pop(L, 1);
    return false;
}

bool BenchmarkLua::call(lua_State* L, const char* function) {
    lua_getglobal(L, function);
    if (lua_pcall(L, 0, 0, 0) == LUA_OK) {
        return true;
    }

    std::fprintf(stderr, "%s\n", lua_tostring(L, -1));
    lua_pop(L, 1);
    return false;
}

bool BenchmarkLua::measureFrames(lua_State* L, std::string_view name, const char* function, int frames) {
    std::vector<double> milliseconds;
    milliseconds.reserve(static_cast<std::size_t>(frames));
    for (int frame = 0; frame < frames; ++frame) {
        const auto start = std::chrono::steady_clock::now();
        if (!call(L, function)) {
            return false;
        }

        milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }

    BenchmarkTable::addRow(name, milliseconds);
    return true;
}

} // namespace haylen::bench
