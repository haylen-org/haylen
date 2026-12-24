// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `18fa8a00bf8f30980364a9bdb88f9d3d5f0ba07a8939ad7a839709166c8e4e8a`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/3d/particles/ModuleClient.hpp"
#include "haylen/3d/particles/ModulesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles3d {

// The provider of the service `haylen.particles3d.Modules` that a Lua table gives, calling the method of the table with the name of each function. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
class ScriptedModulesProvider final : public haylen::particles3d::ModulesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedModulesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.particles3d.Modules";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::particles3d::ModuleClient module, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, module.getObject(), "haylen.particles3d.Module", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle module) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, module);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::particles3d::ModuleClient find(std::string_view name) override {
        haylen::particles3d::ModuleClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readParticles3dModuleObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::particles3d::ModuleClient readParticles3dModuleObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.particles3d.Module", object)) {
            return haylen::particles3d::ModuleClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.particles3d.Module", "The interface \"haylen.particles3d.Module\" stays out of Lua. An emitter runs its modules in every update over the arrays of its particles, which a call across the Lua boundary would make the hottest path of the particles, so scripts name the modules of plugins in the `modules` of an emitter through `haylen.particles3d`. Implement it in the engine part of the plugin.");
        return haylen::particles3d::ModuleClient();
    }
};

} // namespace haylen::lua::particles3d
