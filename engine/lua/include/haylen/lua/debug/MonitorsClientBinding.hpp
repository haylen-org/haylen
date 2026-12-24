// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `be361742f8bea29bbff092a2c5a70ddaeada97a97d5d195e59c483a66a2004b1`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/debug/MonitorClient.hpp"
#include "haylen/debug/MonitorsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/debug/ScriptedMonitorProvider.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.Monitors` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The monitors that the statistics sample once per frame, at the end of the frame, and show by name with their history.
class MonitorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Monitors";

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
            const haylen::debug::MonitorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto monitor = readDebugMonitorObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, monitor, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::MonitorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto monitor = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(monitor);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::debug::MonitorClient readDebugMonitorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.debug.Monitor", object)) {
            return haylen::debug::MonitorClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::debug::ScriptedMonitorProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.debug.Monitor", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::debug::MonitorClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.debug.Monitor");
        return haylen::debug::MonitorClient();
    }
};

} // namespace haylen::lua::debug
