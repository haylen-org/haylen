// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a747f8ce13c28b8b1b0b74a45492371699b768ce16f9e8580477a7695791b6e3`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/InterpolatorClient.hpp"
#include "haylen/tweens/InterpolatorsProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the service `haylen.tweens.Interpolators` that a Lua table gives, calling the method of the table with the name of each function. The interpolators that plugins add by name, which a tween names in `interpolator` in place of the blend of the kind of its value.
class ScriptedInterpolatorsProvider final : public haylen::tweens::InterpolatorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedInterpolatorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Interpolators";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::tweens::InterpolatorClient interpolator, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, interpolator.getObject(), "haylen.tweens.Interpolator", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle interpolator) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, interpolator);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
