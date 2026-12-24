// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b21dad8468168d79204f6eb86e09e90fc70a41777596fae93ef795a9216c3f3a`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/EasingProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the interface `haylen.tweens.Easing` that a Lua table gives, calling the method of the table with the name of each function. An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress.
class ScriptedEasingProvider final : public haylen::tweens::EasingProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedEasingProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Easing";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"apply"});
    }

    [[nodiscard]] float apply(float progress) noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("apply", [&](lua_State* L) {
                haylen::lua::Stack::push(L, progress);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }
};

} // namespace haylen::lua::tweens
