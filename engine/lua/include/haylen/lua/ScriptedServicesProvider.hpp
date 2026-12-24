// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d2e452a06fe05b2c64cd7208b1e35afa1d2f2bde7a757010a4930cfbea08ee94`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/ServiceClient.hpp"
#include "haylen/lua/ServicesProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The provider of the service `haylen.lua.Services` that a Lua table gives, calling the method of the table with the name of each function. The services that plugins publish for scripts by name, which `haylen.plugins.service` returns: an object of a registered type that a native plugin publishes, or the table that a Lua plugin provides. A name that several plugins publish answers with the one published last, so a plugin replaces what scripts reach under a name.
class ScriptedServicesProvider final : public haylen::lua::ServicesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedServicesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.lua.Services";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::lua::ServiceClient service, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, service.getObject(), "haylen.lua.Service", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle service) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, service);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua
