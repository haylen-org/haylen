// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5b1b9738ecae112e36b376b9e97538ca2c5d5cb0d842b4465cd7f9384142d0cf`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedMatchmakerProvider.hpp"
#include "haylen/net/MatchmakerClient.hpp"
#include "haylen/net/MatchmakersProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Matchmakers` that a Lua table gives, calling the method of the table with the name of each function. The matchmakers that plugins add by name, where players meet before a match.
class ScriptedMatchmakersProvider final : public haylen::net::MatchmakersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMatchmakersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Matchmakers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::net::MatchmakerClient matchmaker, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, matchmaker.getObject(), "haylen.net.Matchmaker", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle matchmaker) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, matchmaker);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::net::MatchmakerClient find(std::string_view name) override {
        haylen::net::MatchmakerClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readNetMatchmakerObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::MatchmakerClient readNetMatchmakerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Matchmaker", object)) {
            return haylen::net::MatchmakerClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.net.Matchmaker")) {
                return haylen::net::MatchmakerClient(kept->getProvidedObject());
            }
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

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
