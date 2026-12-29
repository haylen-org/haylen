// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `460d01e873f6ce30b49e53ac88e5ffdb6e5622408c4f289d3e3a42d3a2ce5915`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/ConsoleCommandClient.hpp"
#include "haylen/debug/ConsoleCommandsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.ConsoleCommands` that a Lua table gives, calling the method of the table with the name of each function. The commands of the developer console, which the console checks and converts the arguments of before their handlers run.
class ScriptedConsoleCommandsProvider final : public haylen::debug::ConsoleCommandsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedConsoleCommandsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.ConsoleCommands";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, std::string_view help, std::span<const HaylenString> parameters, haylen::debug::ConsoleCommandClient command, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::Stack::push(L, help);
            pushStringList(L, parameters);
            haylen::lua::ContractValues::pushObject(L, command.getObject(), "haylen.debug.ConsoleCommand", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 5, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle command) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, command);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::debug
