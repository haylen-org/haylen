// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b8df3e60db60eb736cc8926a8141833abeb596f522790b536652bcc1b0deb1d4`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/ConsoleClient.hpp"
#include "haylen/debug/ConsoleProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.Console` that a Lua table gives, calling the method of the table with the name of each function. The developer console, which runs the commands of the engine, the plugins and the app from a line of text, such as `gold 50` or `say "Hello there"`, for the terminal of the development server, the web page and the app.
class ScriptedConsoleProvider final : public haylen::debug::ConsoleProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConsoleProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Console";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"run"});
    }

    [[nodiscard]] haylen::debug::ConsoleClient::Result run(std::string_view line) noexcept override {
        results.clear();
        haylen::debug::ConsoleClient::Result result{};
        try {
            // clang-format off
            runMethod("run", [&](lua_State* L) {
                haylen::lua::Stack::push(L, line);
                callMethod(L, 1, 1);
                result = readDebugConsoleResult(L, -1, results);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    [[nodiscard]] static haylen::debug::ConsoleClient::Result readDebugConsoleResult(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::debug::ConsoleClient::Result result;
        haylen::lua::ContractValues::readField(L, table, "ok", [&] { result.ok = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "output", [&] { result.output = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::debug
