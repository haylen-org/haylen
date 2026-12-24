// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eea72176b0046bd15117d39c5a70de2454f3cb2367b8205f6049d783b71b64da`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedMatchmakerProvider.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakersClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Matchmakers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The matchmakers that plugins add by name, where players meet before a match.
class MatchmakersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Matchmakers";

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
            const haylen::net::MatchmakersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto matchmaker = readNetMatchmakerObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, matchmaker, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::MatchmakersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto matchmaker = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(matchmaker);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::MatchmakersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Matchmaker");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::MatchmakerClient readNetMatchmakerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Matchmaker", object)) {
            return haylen::net::MatchmakerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedMatchmakerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Matchmaker", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::MatchmakerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Matchmaker");
        return haylen::net::MatchmakerClient();
    }
};

} // namespace haylen::lua::net
