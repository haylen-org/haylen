// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `da031e1f0d94eb84694f49308c63fcbca843b8849454a687c2bf75296f9faa07`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/MonitorClient.hpp"
#include "haylen/debug/MonitorsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.Monitors` that a Lua table gives, calling the method of the table with the name of each function. The monitors that the statistics sample once per frame, at the end of the frame, and show by name with their history.
class ScriptedMonitorsProvider final : public haylen::debug::MonitorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMonitorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Monitors";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::debug::MonitorClient monitor, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, monitor.getObject(), "haylen.debug.Monitor", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle monitor) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, monitor);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
