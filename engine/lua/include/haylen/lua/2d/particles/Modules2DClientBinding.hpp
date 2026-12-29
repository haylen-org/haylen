// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8583fe3b5d4f253d6e115a6709fd5b0490cad0c51940d887a8142f524c7308c4`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/2d/particles/Module2DClient.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles2d {

// The client of the service `haylen.particles2d.Modules2D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles2d` files of their effects.
class Modules2DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.particles2d.Modules2D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::particles2d::Modules2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto module = readParticles2dModule2DObject(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, module, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::particles2d::Modules2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto module = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(module);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::particles2d::Modules2DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.particles2d.Module2D");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::particles2d::Module2DClient readParticles2dModule2DObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.particles2d.Module2D", object)) {
            return haylen::particles2d::Module2DClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.particles2d.Module2D", "The interface \"haylen.particles2d.Module2D\" stays out of Lua. An emitter runs its modules in every update over the arrays of its particles, which a call across the Lua boundary would make the hottest path of the particles, so scripts name the modules of plugins in the `modules` of an emitter through `haylen.particles2d`. Implement it in the engine part of the plugin.");
        return haylen::particles2d::Module2DClient();
    }
};

} // namespace haylen::lua::particles2d
