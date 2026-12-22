// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1bb3377b063290288c404f47340f285c6b8f73319fe6e97b4b61a441ca4ae281`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/EasingClient.hpp"
#include "haylen/tweens/EasingsProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the service `haylen.tweens.Easings` that a Lua table gives, calling the method of the table with the name of each function. The easing curves that plugins add by name, which tweens and the transitions of scenes take next to the standard curves.
class ScriptedEasingsProvider final : public haylen::tweens::EasingsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedEasingsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Easings";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::tweens::EasingClient easing, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, easing.getObject(), "haylen.tweens.Easing", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle easing) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, easing);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::tweens
