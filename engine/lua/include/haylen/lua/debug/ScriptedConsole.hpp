// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b695affe4599bf89a270834f61c057252acdc8e8aa3a2b5c3cd6451838d90dd5`.
#pragma once

#include <lua.hpp>

#include <deque>
#include <exception>
#include <string>
#include <string_view>

#include "haylen/debug/ConsoleProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of `haylen.debug.Console` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The developer console, which runs the commands of the engine, the plugins and the app from a line of text, such as `gold 50` or `say "Hello there"`, for the terminal of the development server, the web page and the app.
class ScriptedConsole final : public haylen::debug::ConsoleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConsole() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.debug.Console";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::debug::ConsoleClient::Result run(std::string_view line) noexcept override {
        texts.clear();
        haylen::debug::ConsoleClient::Result result{};
        try {
            // clang-format off
            runMethod("run", [&](lua_State* L) {
                haylen::lua::Stack::push(L, line);
                callMethod(L, 1, 1);
                result = readConsoleResult(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    [[nodiscard]] haylen::debug::ConsoleClient::Result readConsoleResult(lua_State* L, int index) {
        haylen::debug::ConsoleClient::Result result;
        lua_getfield(L, index, "ok");
        if (!lua_isnil(L, -1)) {
            result.ok = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "output");
        if (!lua_isnil(L, -1)) {
            result.output = texts.emplace_back(haylen::lua::Stack::read<std::string>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    std::deque<std::string> texts;
};

} // namespace haylen::lua::debug
