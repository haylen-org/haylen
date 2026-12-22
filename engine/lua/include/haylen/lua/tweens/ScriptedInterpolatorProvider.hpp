// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3ebb81f041867ca558c111f535952525ea8e0256bd84baeeb86905713da4f43a`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/InterpolatorProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the interface `haylen.tweens.Interpolator` that a Lua table gives, calling the method of the table with the name of each function. A blend of the start and the end of a value that a plugin adds by name, such as colors in a color space of its own or a value of a type of the plugin, which a tween names in `interpolator` in place of the blend of the kind of the value.
class ScriptedInterpolatorProvider final : public haylen::tweens::InterpolatorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedInterpolatorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Interpolator";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] const haylen::core::Variant& interpolate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) override {
        // clang-format off
        runMethod("interpolate", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, from);
            haylen::lua::VariantConverter::push(L, to);
            haylen::lua::Stack::push(L, progress);
            callMethod(L, 3, 1);
            interpolateResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return interpolateResult;
    }

  private:
    haylen::core::Variant interpolateResult;
};

} // namespace haylen::lua::tweens
