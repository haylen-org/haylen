// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d98aaba2395cf9272eee1dacebd8fc56cd365f437526f64bd90dd06afce7c9f6`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/viewport/ScalingPolicy.hpp"
#include "haylen/viewport/ViewportClient.hpp"
#include "haylen/viewport/ViewportProvider.hpp"

namespace haylen::lua::viewport {

// The provider of the service `haylen.viewport.Viewport` that a Lua table gives, calling the method of the table with the name of each function. Maps the design space of the app onto the framebuffer of its window, again at the start of every frame and whenever the scaling, the design size or the safe area changes.
class ScriptedViewportProvider final : public haylen::viewport::ViewportProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedViewportProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.viewport.Viewport";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getMapping", "setScaling", "setDesignSize", "toDesign", "toFramebuffer"});
    }

    [[nodiscard]] haylen::viewport::ViewportClient::Mapping getMapping() noexcept override {
        haylen::viewport::ViewportClient::Mapping result{};
        try {
            // clang-format off
            runMethod("getMapping", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readViewportViewportMapping(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setScaling(haylen::viewport::ScalingPolicy scaling) override {
        // clang-format off
        runMethod("setScaling", [&](lua_State* L) {
            haylen::lua::Stack::push(L, scaling);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void setDesignSize(haylen::math::Vec2 size) override {
        // clang-format off
        runMethod("setDesignSize", [&](lua_State* L) {
            haylen::lua::Stack::push(L, size);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::math::Vec2 toDesign(haylen::math::Vec2 point) noexcept override {
        haylen::math::Vec2 result{};
        try {
            // clang-format off
            runMethod("toDesign", [&](lua_State* L) {
                haylen::lua::Stack::push(L, point);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::math::Vec2 toFramebuffer(haylen::math::Vec2 point) noexcept override {
        haylen::math::Vec2 result{};
        try {
            // clang-format off
            runMethod("toFramebuffer", [&](lua_State* L) {
                haylen::lua::Stack::push(L, point);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    [[nodiscard]] static haylen::viewport::ViewportClient::Mapping readViewportViewportMapping(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::viewport::ViewportClient::Mapping result;
        haylen::lua::ContractValues::readField(L, table, "framebufferSize", [&] { result.framebufferSize = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "designSize", [&] { result.designSize = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scaling", [&] { result.scaling = haylen::lua::Stack::read<haylen::viewport::ScalingPolicy>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pixelRect", [&] { result.pixelRect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "visibleRect", [&] { result.visibleRect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "safeRect", [&] { result.safeRect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::viewport
