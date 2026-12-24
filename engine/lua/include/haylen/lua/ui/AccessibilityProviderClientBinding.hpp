// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7b2056afe37405964725419274e85acf77bb9448e6d33b1934c216e2ad92d631`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedAccessibilityElementsProvider.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/ui/AccessibilityElementsClient.hpp"
#include "haylen/ui/AccessibilityProviderClient.hpp"

namespace haylen::lua::ui {

// The client of the interface `haylen.ui.AccessibilityProvider` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What screen readers read for something that a plugin draws without nodes of the UI, such as a layer of its own or a game in a play area, and how it answers their actions.
class AccessibilityProviderClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.AccessibilityProvider";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"describe", &describe},
            {"perform", &perform},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int describe(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::AccessibilityProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto elements = readUiAccessibilityElementsObject(L, 2, storage);
            client.describe(elements);
            return 0;
        });
        // clang-format on
    }

    static int perform(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::AccessibilityProviderClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto element = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto action = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Action>(L, 3);
            const auto result = client.perform(element, action);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::AccessibilityElementsClient readUiAccessibilityElementsObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.AccessibilityElements", object)) {
            return haylen::ui::AccessibilityElementsClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedAccessibilityElementsProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.AccessibilityElements", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::AccessibilityElementsClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.AccessibilityElements");
        return haylen::ui::AccessibilityElementsClient();
    }
};

} // namespace haylen::lua::ui
