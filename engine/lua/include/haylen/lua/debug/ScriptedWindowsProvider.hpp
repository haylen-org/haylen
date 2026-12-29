// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b4210ac0071cbd9258196d69b73ed2437e12f3270fe88c5f6e3f19e039a8862a`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/WindowClient.hpp"
#include "haylen/debug/WindowsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.Windows` that a Lua table gives, calling the method of the table with the name of each function. The windows of the debug tools, such as the statistics and the inspector, which show in the debug layer of the UI in the order they were added.
class ScriptedWindowsProvider final : public haylen::debug::WindowsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWindowsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Windows";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(haylen::debug::WindowClient window, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, window.getObject(), "haylen.debug.Window", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle window) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, window);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
