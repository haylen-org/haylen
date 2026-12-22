// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cde0cc1848aa60453f32d9c5096347ae702cd16322a6a7db64c2d44eb26552f6`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/xr/ScriptedRuntimeProvider.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimesClient.hpp"

namespace haylen::lua::xr {

// The client of the service `haylen.xr.Runtimes` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The runtimes of XR that the engine, the platforms and plugins add, which the engine asks for the modes of sessions, the runtime added last first.
class RuntimesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Runtimes";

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
            const haylen::xr::RuntimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto runtime = readXrRuntimeObject(L, 2, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 3);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(runtime, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::RuntimesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto runtime = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(runtime);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::xr::RuntimeClient readXrRuntimeObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Runtime", object)) {
            return haylen::xr::RuntimeClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::xr::ScriptedRuntimeProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::xr::RuntimeClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Runtime", true);
        return haylen::xr::RuntimeClient();
    }
};

} // namespace haylen::lua::xr
