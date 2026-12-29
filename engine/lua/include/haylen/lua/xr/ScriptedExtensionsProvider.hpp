// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bf059d4a6d4469c557525715f26f1f519d2d5fbdde06727aba8f4733002f540f`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/xr/ExtensionClient.hpp"
#include "haylen/xr/ExtensionsProvider.hpp"

namespace haylen::lua::xr {

// The provider of the service `haylen.xr.Extensions` that a Lua table gives, calling the method of the table with the name of each function. The extensions of the sessions of XR that plugins add, which every session that opens after an extension was added asks for its features and tells of its frames.
class ScriptedExtensionsProvider final : public haylen::xr::ExtensionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedExtensionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.xr.Extensions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(haylen::xr::ExtensionClient extension, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, extension.getObject(), "haylen.xr.Extension", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle extension) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, extension);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::xr
