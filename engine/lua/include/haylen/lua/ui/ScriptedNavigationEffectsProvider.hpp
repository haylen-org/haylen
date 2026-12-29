// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8f7f400fdd5a7b34d08b4b810f7b043d3a3b68426678d037e0cda1f49da3b2dd`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"
#include "haylen/ui/NavigationEffectsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.NavigationEffects` that a Lua table gives, calling the method of the table with the name of each function. The effects that the transitions of the navigation name, the built-in `slide`, `fade`, `rise` and `none` and those that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends.
class ScriptedNavigationEffectsProvider final : public haylen::ui::NavigationEffectsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNavigationEffectsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.NavigationEffects";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::ui::NavigationEffectClient effect, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, effect.getObject(), "haylen.ui.NavigationEffect", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle effect) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, effect);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
