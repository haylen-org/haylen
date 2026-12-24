// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7fc055c261f18af40b37f983da6bcf74aa02e3309d4d7de6a20548e7cf5ca6c7`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedHttpInterceptorProvider.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"
#include "haylen/net/HttpInterceptorsClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.HttpInterceptors` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The interceptors that plugins add to the HTTP requests of the app that are not confidential, in the order they were added.
class HttpInterceptorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.HttpInterceptors";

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
            const haylen::net::HttpInterceptorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto interceptor = readNetHttpInterceptorObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, interceptor, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpInterceptorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto interceptor = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(interceptor);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::HttpInterceptorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.HttpInterceptor");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::HttpInterceptorClient readNetHttpInterceptorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.HttpInterceptor", object)) {
            return haylen::net::HttpInterceptorClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedHttpInterceptorProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.HttpInterceptor", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::HttpInterceptorClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.HttpInterceptor");
        return haylen::net::HttpInterceptorClient();
    }
};

} // namespace haylen::lua::net
