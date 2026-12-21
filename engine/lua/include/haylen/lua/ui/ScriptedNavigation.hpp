// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2bc0d3ef55f457ef710069a8b1e9ff432727e0ef924e11be35be747d500fb3ae`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/NavigationProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.Navigation` that a Lua table gives, calling the method of the table with the name of each function. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class ScriptedNavigation final : public haylen::ui::NavigationProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNavigation() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Navigation";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] bool canGoBack() override {
        bool result{};
        // clang-format off
        runMethod("canGoBack", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] bool goBack() override {
        bool result{};
        // clang-format off
        runMethod("goBack", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }

    void showMessage(const haylen::core::Variant& properties) override {
        // clang-format off
        runMethod("showMessage", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, properties);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
