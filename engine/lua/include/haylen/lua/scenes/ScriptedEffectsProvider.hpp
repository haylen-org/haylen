// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `6c8e072e08ae89c407ac177d5a4a6c8e77f131cbb4e712896c9eda6d0998829e`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/scenes/EffectFactoryClient.hpp"
#include "haylen/scenes/EffectsProvider.hpp"

namespace haylen::lua::scenes {

// The provider of the service `haylen.scenes.Effects` that a Lua table gives, calling the method of the table with the name of each function. The effects of transitions that renderers and plugins add by name, which a change names in `transition` and `makeEffect` of `haylen.scenes.Scenes` makes.
class ScriptedEffectsProvider final : public haylen::scenes::EffectsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedEffectsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.scenes.Effects";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view name, haylen::scenes::EffectFactoryClient factory, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, factory.getObject(), "haylen.scenes.EffectFactory", &lent);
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

} // namespace haylen::lua::scenes
