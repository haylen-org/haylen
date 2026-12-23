// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `90d71ae954ccea6c5238a203342f947a134cc4784e230fee8d8b0df34e14dc0d`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedTransportProvider.hpp"
#include "haylen/net/TransportClient.hpp"
#include "haylen/net/TransportsProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Transports` that a Lua table gives, calling the method of the table with the name of each function. The transports that plugins add by name, which open the peers of sessions of players next to the sessions of the engine.
class ScriptedTransportsProvider final : public haylen::net::TransportsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTransportsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Transports";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::net::TransportClient transport, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, transport.getObject(), "haylen.net.Transport", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle transport) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, transport);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::net::TransportClient find(std::string_view name) override {
        haylen::net::TransportClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readNetTransportObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::TransportClient readNetTransportObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Transport", object)) {
            return haylen::net::TransportClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.net.Transport")) {
                return haylen::net::TransportClient(kept->getProvidedObject());
            }
            auto provider = std::make_unique<haylen::lua::net::ScriptedTransportProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::TransportClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Transport", true);
        return haylen::net::TransportClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
