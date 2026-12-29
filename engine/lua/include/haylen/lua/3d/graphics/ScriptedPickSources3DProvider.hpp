// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `75e7cc09340055bd0b16dd38e30db8e64df98e8cb6243c3a7c38d23418b7ab16`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/3d/graphics/PickSources3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::graphics3d {

// The provider of the service `haylen.graphics3d.PickSources3D` that a Lua table gives, calling the method of the table with the name of each function. The sources of picks of plugins, which tell the inspector where the instances of render worlds stand and move them. While a person picks on the screen in development, the inspector selects the instance under the press and shows a gizmo at its place. An instance that a plugin places itself, such as a car that its simulation drives, stands where its source says, and a drag of the gizmo reaches the source, which moves what it keeps, so the next frame does not take the edit back. An instance that no source places stands at its place in the world, and the gizmo moves it there.
class ScriptedPickSources3DProvider final : public haylen::graphics3d::PickSources3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPickSources3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.PickSources3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::graphics3d::PickSource3DClient source, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, source.getObject(), "haylen.graphics3d.PickSource3D", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle source) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, source);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::graphics3d
