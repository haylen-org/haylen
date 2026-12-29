// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `90ac03e11c12e3eb437cc7aa0b728755e292a12f50b978b0f02ac49d936195fa`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedPeerProvider.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/PeersProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Peers` that a Lua table gives, calling the method of the table with the name of each function. The peers that the app and its plugins share by name, so one of them opens the session and another one plays over it, such as a plugin that rolls a match back over the peer of the app, or an app over the peer of the network of a store. Whoever shares a peer keeps it. A message is read once, so one side alone calls `receive`, the one that the documentation of the plugin names.
class ScriptedPeersProvider final : public haylen::net::PeersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPeersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Peers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::net::PeerClient peer, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, peer.getObject(), "haylen.net.Peer", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle peer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, peer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::net::PeerClient find(std::string_view name) override {
        haylen::net::PeerClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readNetPeerBorrowedObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::PeerClient readNetPeerBorrowedObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Peer", object)) {
            return haylen::net::PeerClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.net.Peer")) {
                return haylen::net::PeerClient(kept->getProvidedObject());
            }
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

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
