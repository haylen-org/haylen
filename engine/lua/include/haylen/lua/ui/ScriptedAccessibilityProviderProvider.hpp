// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `217950f27a2b0778f3799cd0f09e5cac9640fd1660ba915334dd397dfcac9d3e`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/AccessibilityProviderProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.AccessibilityProvider` that a Lua table gives, calling the method of the table with the name of each function. What screen readers read for something that a plugin draws without nodes of the UI, such as a layer of its own or a game in a play area, and how it answers their actions.
class ScriptedAccessibilityProviderProvider final : public haylen::ui::AccessibilityProviderProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAccessibilityProviderProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.AccessibilityProvider";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"describe", "perform"});
    }

    void describe(haylen::ui::AccessibilityElementsClient elements) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("describe", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, elements.getObject(), "haylen.ui.AccessibilityElements", &lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] bool perform(std::uint64_t element, haylen::platform::AccessibilityClient::Action action) override {
        bool result{};
        // clang-format off
        runMethod("perform", [&](lua_State* L) {
            haylen::lua::Stack::push(L, element);
            haylen::lua::Stack::push(L, action);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<bool>(L, -1);
        });
        // clang-format on
        return result;
    }
};

} // namespace haylen::lua::ui
