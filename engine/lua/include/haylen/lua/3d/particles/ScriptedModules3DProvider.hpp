// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e3a96ded4846d0182f914a37fa5706c00f8154e8ae714b2a0636614770844c1c`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/particles/Module3DClient.hpp"
#include "haylen/3d/particles/Modules3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles3d {

// The provider of the service `haylen.particles3d.Modules3D` that a Lua table gives, calling the method of the table with the name of each function. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects.
class ScriptedModules3DProvider final : public haylen::particles3d::Modules3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedModules3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.particles3d.Modules3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::particles3d::Module3DClient module, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, module.getObject(), "haylen.particles3d.Module3D", &lent);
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

    [[nodiscard]] haylen::particles3d::Module3DClient find(std::string_view name) override {
        haylen::particles3d::Module3DClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readParticles3dModule3DObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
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
