// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `342c7c80a330c553a99b1bced6eef60d2117dd7fdde32ddc585c87f7b81df925`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/ConsoleCommandProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.ConsoleCommand` that a Lua table gives, calling the method of the table with the name of each function. The handler of a command of the developer console.
class ScriptedConsoleCommandProvider final : public haylen::debug::ConsoleCommandProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConsoleCommandProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.ConsoleCommand";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"run"});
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
