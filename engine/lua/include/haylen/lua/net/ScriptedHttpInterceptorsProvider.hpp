// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `984985c2d2ec7c395a7671c7d81dedf19188b57c59184d7707c20f2aeb54ff1c`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedHttpInterceptorProvider.hpp"
#include "haylen/net/HttpInterceptorClient.hpp"
#include "haylen/net/HttpInterceptorsProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.HttpInterceptors` that a Lua table gives, calling the method of the table with the name of each function. The interceptors that plugins add to the HTTP requests of the app that are not confidential, in the order they were added.
class ScriptedHttpInterceptorsProvider final : public haylen::net::HttpInterceptorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedHttpInterceptorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.HttpInterceptors";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::net::HttpInterceptorClient interceptor, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, interceptor.getObject(), "haylen.net.HttpInterceptor", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle interceptor) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, interceptor);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::net::HttpInterceptorClient find(std::string_view name) override {
        haylen::net::HttpInterceptorClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readNetHttpInterceptorObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::HttpInterceptorClient readNetHttpInterceptorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.HttpInterceptor", object)) {
            return haylen::net::HttpInterceptorClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.net.HttpInterceptor")) {
                return haylen::net::HttpInterceptorClient(kept->getProvidedObject());
            }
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

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
