// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `38cfedb21ecb176792d215c0e5159e922165bdd65aa80c7fd43fa355f3bd36d4`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"
#include "haylen/scenes/SceneTypesProvider.hpp"

namespace haylen::lua::scenes {

// The provider of the service `haylen.scenes.SceneTypes` that a Lua table gives, calling the method of the table with the name of each function. The types of scenes that plugins add by name, which `Scenes.push` and `Scenes.replace` make scenes of.
class ScriptedSceneTypesProvider final : public haylen::scenes::SceneTypesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSceneTypesProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.scenes.SceneTypes";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::scenes::SceneTypeClient type, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, type.getObject(), "haylen.scenes.SceneType", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle type) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, type);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::scenes
