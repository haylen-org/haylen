// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c89915fbd5bc0e1ca69d32e04d539a965569eba0cb4f68625d2e77017238e471`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"
#include "haylen/ui/AccessibilityProvidersProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.AccessibilityProviders` that a Lua table gives, calling the method of the table with the name of each function. The providers of what screen readers read for what plugins draw without nodes of the UI.
class ScriptedAccessibilityProvidersProvider final : public haylen::ui::AccessibilityProvidersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAccessibilityProvidersProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.AccessibilityProviders";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    HaylenHandle add(std::string_view label, haylen::ui::AccessibilityProviderClient provider, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, label);
            haylen::lua::ContractValues::pushObject(L, provider.getObject(), "haylen.ui.AccessibilityProvider", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle provider) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, provider);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
