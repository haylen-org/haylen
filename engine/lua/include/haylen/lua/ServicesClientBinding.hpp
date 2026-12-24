// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `31ab2ac382cd099cce8227e51aea00614ae38cee72d71cfd4495d791cbdc511c`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedServiceProvider.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/ServicesClient.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The client of the service `haylen.lua.Services` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The services that plugins publish for scripts by name, which `haylen.plugins.service` returns: an object of a registered type that a native plugin publishes, or the table that a Lua plugin provides. A name that several plugins publish answers with the one published last, so a plugin replaces what scripts reach under a name.
class ServicesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.lua.Services";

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
            const haylen::lua::ServicesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto service = readLuaServiceObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, service, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::lua::ServicesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto service = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(service);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::lua::ServiceClient readLuaServiceObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.lua.Service", object)) {
            return haylen::lua::ServiceClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ScriptedServiceProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.lua.Service", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::lua::ServiceClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.lua.Service");
        return haylen::lua::ServiceClient();
    }
};

} // namespace haylen::lua
