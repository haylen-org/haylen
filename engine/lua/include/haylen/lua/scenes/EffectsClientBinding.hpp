// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b754e529a5639824437e1840b93c223ebdb32552b215c0d5f6c3b79ee4ef7e29`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/scenes/EffectFactoryClient.hpp"
#include "haylen/scenes/EffectsClient.hpp"

namespace haylen::lua::scenes {

// The client of the service `haylen.scenes.Effects` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The effects of transitions that renderers and plugins add by name, which a change names in `transition` and `makeEffect` of `haylen.scenes.Scenes` makes.
class EffectsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.scenes.Effects";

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
            const haylen::scenes::EffectsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto factory = readScenesEffectFactoryObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, factory, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::scenes::EffectsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto factory = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(factory);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::scenes::EffectFactoryClient readScenesEffectFactoryObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.scenes.EffectFactory", object)) {
            return haylen::scenes::EffectFactoryClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.scenes.EffectFactory", "The interface \"haylen.scenes.EffectFactory\" stays out of Lua. Scripts add their effects with `scene.addEffect`, which hands the service a factory that calls the function of the script. Implement it in the engine part of the plugin.");
        return haylen::scenes::EffectFactoryClient();
    }
};

} // namespace haylen::lua::scenes
