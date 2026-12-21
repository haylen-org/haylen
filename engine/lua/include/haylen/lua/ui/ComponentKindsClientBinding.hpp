// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eac162a546276c3ec5cd058204f99659b25e3d60700cb5ddf68c4b95e1d339d5`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedComponentKind.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.ComponentKinds` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`.
class ComponentKindsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.ComponentKinds";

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
            const haylen::ui::ComponentKindsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto type = haylen::lua::Stack::read<std::uint32_t>(L, 3);
            const auto component = readUiComponentKindObject(L, 4, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 5);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(kind, type, component, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::ComponentKindsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto component = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(component);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::ComponentKindClient readUiComponentKindObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.ComponentKind", object)) {
            return haylen::ui::ComponentKindClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedComponentKind>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::ComponentKindClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.ComponentKind", true);
        return haylen::ui::ComponentKindClient();
    }
};

} // namespace haylen::lua::ui
