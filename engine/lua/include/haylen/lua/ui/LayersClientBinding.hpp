// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `fcd67abdec760164429f5a4a9cc3a603d563409bc2b4b14643cdea7111d3e5cc`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/ui/ScriptedLayerProvider.hpp"
#include "haylen/ui/LayerClient.hpp"
#include "haylen/ui/LayersClient.hpp"

namespace haylen::lua::ui {

// The client of the service `haylen.ui.Layers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The layers that plugins add to the layer stack of the UI.
class LayersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.ui.Layers";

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
            const haylen::ui::LayersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto layer = readUiLayerObject(L, 2, storage);
            const auto order = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(layer, order, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::ui::LayersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto layer = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(layer);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::ui::LayerClient readUiLayerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.ui.Layer", object)) {
            return haylen::ui::LayerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::ui::ScriptedLayerProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.ui.Layer", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::ui::LayerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.ui.Layer");
        return haylen::ui::LayerClient();
    }
};

} // namespace haylen::lua::ui
