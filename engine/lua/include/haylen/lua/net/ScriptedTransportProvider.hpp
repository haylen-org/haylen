// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f64c7697e01cc89f5d913386c0cdac6a110ddcdd744e0fb94839dfee65e04f34`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/net/ScriptedPeerProvider.hpp"
#include "haylen/net/PeerClient.hpp"
#include "haylen/net/TransportProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Transport` that a Lua table gives, calling the method of the table with the name of each function. A way to open the peers of sessions of players that a plugin adds to `Transports` under a name, such as the network of a store or the relay of a cloud service, so the code of a game opens its peer by the name of a transport and runs on whichever one the app picks.
class ScriptedTransportProvider final : public haylen::net::TransportProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTransportProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Transport";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::net::PeerClient open(haylen::net::PeerClient::Role role, const haylen::core::Variant& options) override {
        haylen::net::PeerClient result{};
        // clang-format off
        runMethod("open", [&](lua_State* L) {
            haylen::lua::Stack::push(L, role);
            haylen::lua::VariantConverter::push(L, options);
            callMethod(L, 2, 1);
            result = readNetPeerObject(L, -1, objects);
            haylen::lua::ContractValues::handOver(L, -1, {}, "the caller of \"open\" of \"haylen.net.Transport\", which the function returned it to");
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::PeerClient readNetPeerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Peer", object)) {
            return haylen::net::PeerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::net::ScriptedPeerProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::net::PeerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Peer");
        return haylen::net::PeerClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
