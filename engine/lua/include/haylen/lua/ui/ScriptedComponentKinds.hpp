// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bafb6c5f278412e663e7798f23386311b2e3cd1ba00f900a3ff933c2e48baed8`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindsProvider.hpp"

namespace haylen::lua::ui {

// The provider of the service `haylen.ui.ComponentKinds` that a Lua table gives, calling the method of the table with the name of each function. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`.
class ScriptedComponentKinds final : public haylen::ui::ComponentKindsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedComponentKinds() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.ComponentKinds";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view kind, std::uint32_t type, haylen::ui::ComponentKindClient component, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, kind);
            haylen::lua::Stack::push(L, type);
            haylen::lua::ContractValues::pushObject(L, component.getObject(), "haylen.ui.ComponentKind", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle component) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, component);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
