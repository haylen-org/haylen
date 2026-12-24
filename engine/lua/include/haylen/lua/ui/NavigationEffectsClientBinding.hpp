// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7cc1ae77e7c03da7727150c1bdc291fe2885d26bfb79d0a21316c8829badcca5`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedNavigationEffectProvider.hpp"
#include "haylen/ui/NavigationEffectClient.hpp"
#include "haylen/ui/NavigationEffectsClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.NavigationEffects` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The effects that the transitions of the navigation name, the built-in `slide`, `fade`, `rise` and `none` and those that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends.
class NavigationEffectsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.NavigationEffects";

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
            const haylen::ui::NavigationEffectsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto effect = readUiNavigationEffectObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, effect, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::NavigationEffectsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto effect = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(effect);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::NavigationEffectClient readUiNavigationEffectObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.NavigationEffect", object)) {
            return haylen::ui::NavigationEffectClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedNavigationEffectProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.NavigationEffect", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::NavigationEffectClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.NavigationEffect");
        return haylen::ui::NavigationEffectClient();
    }
};

} // namespace haylen::lua::ui
