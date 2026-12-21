// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `260ed8e0332bab0d9095df34ac87cd319970cb954e5f5257b6c1859ae30f6374`.
#pragma once

#include <lua.hpp>

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/viewport/ViewportProvider.hpp"

namespace haylen::lua::viewport {

// The provider of `haylen.viewport.Viewport` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. Maps the design space of the app onto the framebuffer of its window, again at the start of every frame and whenever the scaling, the design size or the safe area changes.
class ScriptedViewport final : public haylen::viewport::ViewportProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedViewport() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.viewport.Viewport";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::viewport::ViewportClient::Mapping getMapping() noexcept override {
        haylen::viewport::ViewportClient::Mapping result{};
        try {
            // clang-format off
            runMethod("getMapping", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readViewportMapping(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setScaling(haylen::viewport::ScalingPolicy scaling) noexcept override {
        try {
            // clang-format off
            runMethod("setScaling", [&](lua_State* L) {
                haylen::lua::Stack::push(L, scaling);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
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
    [[nodiscard]] static haylen::viewport::ViewportClient::Mapping readViewportMapping(lua_State* L, int index) {
        haylen::viewport::ViewportClient::Mapping result;
        lua_getfield(L, index, "framebufferSize");
        if (!lua_isnil(L, -1)) {
            result.framebufferSize = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "designSize");
        if (!lua_isnil(L, -1)) {
            result.designSize = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "scaling");
        if (!lua_isnil(L, -1)) {
            result.scaling = haylen::lua::Stack::read<haylen::viewport::ScalingPolicy>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "pixelRect");
        if (!lua_isnil(L, -1)) {
            result.pixelRect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "visibleRect");
        if (!lua_isnil(L, -1)) {
            result.visibleRect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, index, "safeRect");
        if (!lua_isnil(L, -1)) {
            result.safeRect = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::viewport
