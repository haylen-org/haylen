// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5a67ac1433f5520869594b7470d5896d0abd0333fa59bbdb76cffaa2df50fd19`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/xr/ScriptedRuntimeProvider.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SystemRuntimeProvider.hpp"

namespace haylen::lua::xr {

// The provider of the service `haylen.xr.SystemRuntime` that a Lua table gives, calling the method of the table with the name of each function. The runtime of XR of the platform, such as WebXR of a browser, which the runtime of the platform provides and the XR plugin adds to `Runtimes` after the runtime `inline` of every engine.
class ScriptedSystemRuntimeProvider final : public haylen::xr::SystemRuntimeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSystemRuntimeProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.SystemRuntime";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getRuntime"});
    }

    [[nodiscard]] haylen::xr::RuntimeClient getRuntime() override {
        haylen::xr::RuntimeClient result{};
        // clang-format off
        runMethod("getRuntime", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = readXrRuntimeObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::xr::RuntimeClient readXrRuntimeObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Runtime", object)) {
            return haylen::xr::RuntimeClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.xr.Runtime")) {
                return haylen::xr::RuntimeClient(kept->getProvidedObject());
            }
            auto provider = std::make_unique<haylen::lua::xr::ScriptedRuntimeProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.xr.Runtime", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::xr::RuntimeClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Runtime");
        return haylen::xr::RuntimeClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::xr
