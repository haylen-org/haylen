// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c98442c75f39d673abae1808a22392f8f5458e0795148e033f477342055bde04`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/particles/ModuleClient.hpp"
#include "haylen/3d/particles/ModulesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles3d {

// The client of the service `haylen.particles3d.Modules` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
class ModulesClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.particles3d.Modules";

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
            const haylen::particles3d::ModulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto module = readParticles3dModuleObject(L, 3);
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
            const haylen::particles3d::ModulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto module = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(module);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::particles3d::ModulesClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.particles3d.Module");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::particles3d::ModuleClient readParticles3dModuleObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.particles3d.Module", object)) {
            return haylen::particles3d::ModuleClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.particles3d.Module", false);
        return haylen::particles3d::ModuleClient();
    }
};

} // namespace haylen::lua::particles3d
