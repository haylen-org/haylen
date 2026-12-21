// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b42f928c76191ff8f941d43c4e343ef9d233979592f85462c140c6f23f52948d`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/debug/ConsoleCommandProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.ConsoleCommand` that a Lua table gives, calling the method of the table with the name of each function. The handler of a command of the developer console.
class ScriptedConsoleCommand final : public haylen::debug::ConsoleCommandProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConsoleCommand() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.ConsoleCommand";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string_view run(std::string_view arguments) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("run", [&](lua_State* L) {
            haylen::lua::Stack::push(L, arguments);
            callMethod(L, 1, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

  private:
    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::debug
