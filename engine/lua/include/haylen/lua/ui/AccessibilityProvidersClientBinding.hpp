// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0060463d3567dff46333f0fb91f4759a3ba2d7565d21383cc5ead3225cbf743f`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedAccessibilityProviderProvider.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"
#include "haylen/ui/AccessibilityProvidersClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.AccessibilityProviders` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The providers of what screen readers read for what plugins draw without nodes of the UI.
class AccessibilityProvidersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.AccessibilityProviders";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::AccessibilityProvidersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto provider = readUiAccessibilityProviderObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(label, provider, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::AccessibilityProvidersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto provider = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(provider);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::AccessibilityProviderClient readUiAccessibilityProviderObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.AccessibilityProvider", object)) {
            return haylen::ui::AccessibilityProviderClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedAccessibilityProviderProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.AccessibilityProvider", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::AccessibilityProviderClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.AccessibilityProvider");
        return haylen::ui::AccessibilityProviderClient();
    }
};

} // namespace haylen::lua::ui
