// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9d24808be9b1dfd2d44f63bf2585e49064d32778936f1ff1420615698f31e0c2`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/MotionFactoryClient.hpp"
#include "haylen/tweens/MotionsProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the service `haylen.tweens.Motions` that a Lua table gives, calling the method of the table with the name of each function. The motions that plugins add by name, which a tween names in `motion` with its parameters, next to the motions of the engine, such as jumps, paths and shakes.
class ScriptedMotionsProvider final : public haylen::tweens::MotionsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMotionsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Motions";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::tweens::MotionFactoryClient factory, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, factory.getObject(), "haylen.tweens.MotionFactory", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle factory) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, factory);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
