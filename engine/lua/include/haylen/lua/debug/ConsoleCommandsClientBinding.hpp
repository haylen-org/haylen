// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8e33150905da3900d815eb656b32127d30373d600bf4acbd3f4879c2eb9d3e8d`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/ConsoleCommandClient.hpp"
#include "haylen/debug/ConsoleCommandsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/debug/ScriptedConsoleCommandProvider.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.ConsoleCommands` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The commands of the developer console, which the console checks and converts the arguments of before their handlers run.
class ConsoleCommandsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.ConsoleCommands";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::ConsoleCommandsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto help = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto parameters = readStringList(L, 4, storage);
            const auto command = readDebugConsoleCommandObject(L, 5, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 6);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, help, parameters, command, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::ConsoleCommandsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto command = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(command);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::debug::ConsoleCommandClient readDebugConsoleCommandObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.debug.ConsoleCommand", object)) {
            return haylen::debug::ConsoleCommandClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::debug::ScriptedConsoleCommandProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.debug.ConsoleCommand", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::debug::ConsoleCommandClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.debug.ConsoleCommand");
        return haylen::debug::ConsoleCommandClient();
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::debug
