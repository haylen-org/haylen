// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1e87c8167a59e0afcad718adfe72705f58f178004e58d0993d630ea3e068341d`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/debug/WindowClient.hpp"
#include "haylen/debug/WindowsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/debug/ScriptedWindowProvider.hpp"

namespace haylen::lua::debug {

// The client of the service `haylen.debug.Windows` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The windows of the debug tools, such as the statistics and the inspector, which show in the debug layer of the UI in the order they were added.
class WindowsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.Windows";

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
            const haylen::debug::WindowsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto window = readDebugWindowObject(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(window, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::WindowsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto window = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(window);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::debug::WindowClient readDebugWindowObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.debug.Window", object)) {
            return haylen::debug::WindowClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::debug::ScriptedWindowProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.debug.Window", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::debug::WindowClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.debug.Window");
        return haylen::debug::WindowClient();
    }
};

} // namespace haylen::lua::debug
