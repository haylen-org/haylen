// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `50944c1370badf7c62b572338117823cce4e3943b2641c7962ae621145415dff`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/2d/particles/Module2DClient.hpp"
#include "haylen/2d/particles/Modules2DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::particles2d {

// The provider of the service `haylen.particles2d.Modules2D` that a Lua table gives, calling the method of the table with the name of each function. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles2d` files of their effects.
class ScriptedModules2DProvider final : public haylen::particles2d::Modules2DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedModules2DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.particles2d.Modules2D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::particles2d::Module2DClient module, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, module.getObject(), "haylen.particles2d.Module2D", &lent);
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

    [[nodiscard]] haylen::particles2d::Module2DClient find(std::string_view name) override {
        haylen::particles2d::Module2DClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readParticles2dModule2DObject(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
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
