// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b60e653c5581fc155046f658eef536c08a170f5da2f74f30fbb7e19a7ca11059`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedPeerProvider.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/PeersClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Peers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The peers that the app and its plugins share by name, so one of them opens the session and another one plays over it, such as a plugin that rolls a match back over the peer of the app, or an app over the peer of the network of a store. Whoever shares a peer keeps it. A message is read once, so one side alone calls `receive`, the one that the documentation of the plugin names.
class PeersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Peers";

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
            const haylen::net::PeersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto peer = readNetPeerObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, peer, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto peer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(peer);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::PeersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Peer");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::PeerClient readNetPeerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Peer", object)) {
            return haylen::net::PeerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedPeerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Peer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::PeerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Peer");
        return haylen::net::PeerClient();
    }
};

} // namespace haylen::lua::net
