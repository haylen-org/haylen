// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b171fa4d4e7c5645f48d28efd7c966dcf77cef3234f2dfc8e8dce4a82856eb65`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/ui/PainterProvider.hpp"

namespace haylen::lua::ui {

// The provider of the interface `haylen.ui.Painter` that a Lua table gives, calling the method of the table with the name of each function. What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it.
class ScriptedPainterProvider final : public haylen::ui::PainterProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedPainterProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.ui.Painter";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void fillRect(haylen::math::Rect2D bounds, float radius, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("fillRect", [&](lua_State* L) {
                haylen::lua::Stack::push(L, bounds);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void strokeRect(haylen::math::Rect2D bounds, float radius, float width, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("strokeRect", [&](lua_State* L) {
                haylen::lua::Stack::push(L, bounds);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, width);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void fillCircle(haylen::math::Vec2 center, float radius, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("fillCircle", [&](lua_State* L) {
                haylen::lua::Stack::push(L, center);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawLine(haylen::math::Vec2 from, haylen::math::Vec2 to, float width, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawLine", [&](lua_State* L) {
                haylen::lua::Stack::push(L, from);
                haylen::lua::Stack::push(L, to);
                haylen::lua::Stack::push(L, width);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawText(haylen::math::Rect2D bounds, std::string_view text, haylen::math::Color color) override {
        // clang-format off
        runMethod("drawText", [&](lua_State* L) {
            haylen::lua::Stack::push(L, bounds);
            haylen::lua::Stack::push(L, text);
            haylen::lua::Stack::push(L, color);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void drawImage(std::string_view path, haylen::math::Rect2D bounds, haylen::math::Color tint) override {
        // clang-format off
        runMethod("drawImage", [&](lua_State* L) {
            haylen::lua::Stack::push(L, path);
            haylen::lua::Stack::push(L, bounds);
            haylen::lua::Stack::push(L, tint);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }

    void pushClip(haylen::math::Rect2D bounds, float radius) noexcept override {
        try {
            // clang-format off
            runMethod("pushClip", [&](lua_State* L) {
                haylen::lua::Stack::push(L, bounds);
                haylen::lua::Stack::push(L, radius);
                callMethod(L, 2, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void popClip() override {
        // clang-format off
        runMethod("popClip", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::ui
