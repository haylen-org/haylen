// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0c14f66cb73b25450beba3be14eadbd332e34718089749c27e7e9ab5df22d994`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/tweens/EasingProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the interface `haylen.tweens.Easing` that a Lua table gives, calling the method of the table with the name of each function. An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress.
class ScriptedEasing final : public haylen::tweens::EasingProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedEasing() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Easing";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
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
