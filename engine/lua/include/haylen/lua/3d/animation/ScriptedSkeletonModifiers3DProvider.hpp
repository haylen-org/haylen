// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `db5289f4ea100528fca01fb02e6e6fd54172d47f7867a08bf40fd59baa82f3f8`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/animation/SkeletonModifier3DClient.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::animation3d {

// The provider of the service `haylen.animation3d.SkeletonModifiers3D` that a Lua table gives, calling the method of the table with the name of each function. The kinds of skeleton modifiers that plugins add by name, which the `kind` of a description names beside those of the engine, such as `twoBone` and `lookAt`.
class ScriptedSkeletonModifiers3DProvider final : public haylen::animation3d::SkeletonModifiers3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSkeletonModifiers3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.animation3d.SkeletonModifiers3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::animation3d::SkeletonModifier3DClient modifier, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, modifier.getObject(), "haylen.animation3d.SkeletonModifier3D", &lent);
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

} // namespace haylen::lua::animation3d
