// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c0c883f5d347bf0f66f9cf4600028103783acc586fd2cbef8226d73cbb79da54`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/2d/animation/SkeletonModifier2DClient.hpp"
#include "haylen/2d/animation/SkeletonModifiers2DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation2d {

// The provider of the service `haylen.animation2d.SkeletonModifiers2D` that a Lua table gives, calling the method of the table with the name of each function. The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the scripts of the app. The engine adds none of its own, since the inverse kinematics of 2D is a constraint of the skeleton.
class ScriptedSkeletonModifiers2DProvider final : public haylen::animation2d::SkeletonModifiers2DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSkeletonModifiers2DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.animation2d.SkeletonModifiers2D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::animation2d::SkeletonModifier2DClient modifier, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, modifier.getObject(), "haylen.animation2d.SkeletonModifier2D", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle modifier) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, modifier);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::animation2d
