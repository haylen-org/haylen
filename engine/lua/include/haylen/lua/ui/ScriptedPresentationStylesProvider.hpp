// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d7e66c600d168de64c51867f9ec7991fdd35510fa2c7dcb0a5b734cb8823363e`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/PresentationStyleClient.hpp"
#include "haylen/ui/PresentationStylesProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.PresentationStyles` that a Lua table gives, calling the method of the table with the name of each function. The styles that presentations name, the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A presentation keeps the style it was presented with and leaves at once if that style leaves before it.
class ScriptedPresentationStylesProvider final : public haylen::ui::PresentationStylesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPresentationStylesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.PresentationStyles";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::ui::PresentationStyleClient style, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, style.getObject(), "haylen.ui.PresentationStyle", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle style) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, style);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
