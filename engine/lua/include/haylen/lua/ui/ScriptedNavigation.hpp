// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e03034ae507649eacf759792975862390afd02f5344117b04b805b00be0bf57b`.
#pragma once

#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/NavigationProvider.hpp"

namespace haylen::lua::ui {

// The provider of `haylen.ui.Navigation` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages.
class ScriptedNavigation final : public haylen::ui::NavigationProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedNavigation() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.ui.Navigation";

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
