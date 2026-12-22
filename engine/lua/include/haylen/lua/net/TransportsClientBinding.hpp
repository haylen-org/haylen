// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3f98c2fac52a027f856c125dd7ea6651ac5bfecacfd686d0ca994b1dd29adc6f`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedTransportProvider.hpp"
#include "haylen/net/TransportClient.hpp"
#include "haylen/net/TransportsClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Transports` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The transports that plugins add by name, which open the peers of sessions of players next to the sessions of the engine.
class TransportsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Transports";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::TransportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto transport = readNetTransportObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, transport, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::TransportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto transport = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(transport);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::TransportsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Transport");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::TransportClient readNetTransportObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Transport", object)) {
            return haylen::net::TransportClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedTransportProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::TransportClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Transport", true);
        return haylen::net::TransportClient();
    }
};

} // namespace haylen::lua::net
