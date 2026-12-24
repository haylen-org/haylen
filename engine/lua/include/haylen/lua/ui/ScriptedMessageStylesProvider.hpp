// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `28c68b2767510ad8278be28d6050f36f4f6e9e3709a37677896cba2674e1590f`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/MessageStyleClient.hpp"
#include "haylen/ui/MessageStylesProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.MessageStyles` that a Lua table gives, calling the method of the table with the name of each function. The styles that messages name, the built-in `toast`, `snackbar` and `banner` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A message keeps the traits of its style from the moment it is shown, so a style that leaves changes no message that shows.
class ScriptedMessageStylesProvider final : public haylen::ui::MessageStylesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMessageStylesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.MessageStyles";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::ui::MessageStyleClient style, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, style.getObject(), "haylen.ui.MessageStyle", &lent);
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
