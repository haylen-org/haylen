// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `69c870a1cf1b581e66c40de9c1628878bb9ff77c09409f32b99aa1705a08bf1f`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimesProvider.hpp"

namespace haylen::lua::xr {

// The provider of the service `haylen.xr.Runtimes` that a Lua table gives, calling the method of the table with the name of each function. The runtimes of XR that the engine, the platforms and plugins add, which the engine asks for the modes of sessions, the runtime added last first.
class ScriptedRuntimesProvider final : public haylen::xr::RuntimesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedRuntimesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Runtimes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(haylen::xr::RuntimeClient runtime, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, runtime.getObject(), "haylen.xr.Runtime", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle runtime) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, runtime);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::xr
