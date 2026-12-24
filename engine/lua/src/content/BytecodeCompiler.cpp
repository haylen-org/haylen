#include "content/BytecodeCompiler.hpp"

#include <lua.hpp>

#include <memory>
#include <stdexcept>
#include <string>

#include "content/BytecodeAbi.hpp"

namespace haylen::lua::content {

std::string BytecodeCompiler::getAbi() const {
    return BytecodeAbi::get();
}

std::string_view BytecodeCompiler::getExtension() const noexcept {
    return ".lua";
}

std::vector<std::uint8_t> BytecodeCompiler::compile(std::string_view source, std::string_view path) const {
    const std::unique_ptr<lua_State, decltype(&lua_close)> state(luaL_newstate(), &lua_close);

    if (state == nullptr) {
        throw std::runtime_error("Lua could not start to compile the module \"" + std::string(path) + "\".");
    }

    lua_State* L = state.get();
    const std::string name = "@" + std::string(path);
    if (luaL_loadbufferx(L, source.data(), source.size(), name.c_str(), "t") != LUA_OK) {
        throw std::invalid_argument("The Lua module \"" + std::string(path) + "\" does not compile: " + lua_tostring(L, -1) + ".");
    }

    std::vector<std::uint8_t> chunk;
    if (lua_dump(L, &BytecodeAbi::append, &chunk, 0) != 0) {
        throw std::runtime_error("Lua could not write the bytecode of the module \"" + std::string(path) + "\".");
    }

    return chunk;
}

} // namespace haylen::lua::content
