// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `54e599b923062bcfac333710eed1636d738ccf89624adacbedeb6885b87f57ce`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/3d/particles/Modules3DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles3d {

// The client of the service `haylen.particles3d.Modules3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
class Modules3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.particles3d.Modules3D";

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
            const haylen::particles3d::Modules3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto module = readParticles3dModule3DObject(L, 3);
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
            const haylen::particles3d::Modules3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto module = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(module);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::particles3d::Modules3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.particles3d.Module3D");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::particles3d::Module3DClient readParticles3dModule3DObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.particles3d.Module3D", object)) {
            return haylen::particles3d::Module3DClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.particles3d.Module3D", "The interface \"haylen.particles3d.Module3D\" stays out of Lua. An emitter runs its modules in every update over the arrays of its particles, which a call across the Lua boundary would make the hottest path of the particles, so scripts name the modules of plugins in the `modules` of an emitter through `haylen.particles3d`. Implement it in the engine part of the plugin.");
        return haylen::particles3d::Module3DClient();
    }
};

} // namespace haylen::lua::particles3d
