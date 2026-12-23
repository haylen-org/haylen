// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4a435a3f66d2434d050df816f555566e6558aee78b9f130b8f5f677891269989`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/tweens/MotionProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the interface `haylen.tweens.Motion` that a Lua table gives, calling the method of the table with the name of each function. A shape that one value of a tween follows from its start to its end instead of a straight line, such as a wobble or a path of the plugin, which its factory makes for each value that a tween animates. The tween releases it once it ends.
class ScriptedMotionProvider final : public haylen::tweens::MotionProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMotionProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.Motion";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] const haylen::core::Variant& evaluate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) override {
        // clang-format off
        runMethod("evaluate", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, from);
            haylen::lua::VariantConverter::push(L, to);
            haylen::lua::Stack::push(L, progress);
            callMethod(L, 3, 1);
            evaluateResult = haylen::lua::VariantConverter::read(L, -1);
        });
        // clang-format on
        return evaluateResult;
    }

    [[nodiscard]] float getDistance(const haylen::core::Variant& from, const haylen::core::Variant& to) override {
        float result{};
        // clang-format off
        runMethod("getDistance", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, from);
            haylen::lua::VariantConverter::push(L, to);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<float>(L, -1);
        });
        // clang-format on
        return result;
    }

    void release() noexcept override {
        if (isBound()) {
            try {
                // clang-format off
                runMethod("release", [&](lua_State* L) {
                    callMethod(L, 0, 0);
                });
                // clang-format on
            } catch (const std::exception& failure) {
                reportFailure(failure);
            }
        }
        finish();
    }

  private:
    haylen::core::Variant evaluateResult;
};

} // namespace haylen::lua::tweens
