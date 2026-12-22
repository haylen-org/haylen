// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `eeef1206a4eed3a1e0417c2be8724c217f043f13e4c81eb5254ecd713c6187f6`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/2d/particles/ModuleClient.hpp"
#include "haylen/2d/particles/ModulesProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles2d {

// The provider of the service `haylen.particles2d.Modules` that a Lua table gives, calling the method of the table with the name of each function. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles` files of their effects.
class ScriptedModulesProvider final : public haylen::particles2d::ModulesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedModulesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.particles2d.Modules";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::particles2d::ModuleClient module, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, module.getObject(), "haylen.particles2d.Module", &lent);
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

    [[nodiscard]] haylen::particles2d::ModuleClient find(std::string_view name) override {
        haylen::particles2d::ModuleClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readParticles2dModuleObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::particles2d::ModuleClient readParticles2dModuleObject(lua_State* L, int index) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.particles2d.Module", object)) {
            return haylen::particles2d::ModuleClient(object);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.particles2d.Module", false);
        return haylen::particles2d::ModuleClient();
    }
};

} // namespace haylen::lua::particles2d
