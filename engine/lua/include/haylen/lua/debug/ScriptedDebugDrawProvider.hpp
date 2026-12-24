// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f7eb149491450dbfff154131904cce1a7410b1a4060318a79ac39e62d493f883`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawProvider.hpp"
#include "haylen/debug/DrawingDestination.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.DebugDraw` that a Lua table gives, calling the method of the table with the name of each function. Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. Each renderer implements it for what it draws into, and the drawings hand it to every drawer of a drawing that is on.
class ScriptedDebugDrawProvider final : public haylen::debug::DebugDrawProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDebugDrawProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.DebugDraw";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getDestination", "getUnitSize", "drawLine", "drawPolyline", "drawOutline", "drawCircle", "drawRing", "drawArc", "drawText", "setDepthTest"});
    }

    [[nodiscard]] haylen::debug::DrawingDestination getDestination() noexcept override {
        haylen::debug::DrawingDestination result{};
        try {
            // clang-format off
            runMethod("getDestination", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::debug::DrawingDestination>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] float getUnitSize() noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getUnitSize", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void drawLine(haylen::math::Vec3 from, haylen::math::Vec3 to, float thickness, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawLine", [&](lua_State* L) {
                haylen::lua::Stack::push(L, from);
                haylen::lua::Stack::push(L, to);
                haylen::lua::Stack::push(L, thickness);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawPolyline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawPolyline", [&](lua_State* L) {
                pushVec3List(L, points);
                haylen::lua::Stack::push(L, thickness);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawOutline(std::span<const HaylenVec3> points, float thickness, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawOutline", [&](lua_State* L) {
                pushVec3List(L, points);
                haylen::lua::Stack::push(L, thickness);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 3, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawCircle(haylen::math::Vec3 center, float radius, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawCircle", [&](lua_State* L) {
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

    void drawRing(haylen::math::Vec3 center, float radius, float thickness, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawRing", [&](lua_State* L) {
                haylen::lua::Stack::push(L, center);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, thickness);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawArc(haylen::math::Vec3 center, float radius, float thickness, float startAngle, float endAngle, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawArc", [&](lua_State* L) {
                haylen::lua::Stack::push(L, center);
                haylen::lua::Stack::push(L, radius);
                haylen::lua::Stack::push(L, thickness);
                haylen::lua::Stack::push(L, startAngle);
                haylen::lua::Stack::push(L, endAngle);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 6, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void drawText(haylen::math::Vec3 position, std::string_view text, float size, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawText", [&](lua_State* L) {
                haylen::lua::Stack::push(L, position);
                haylen::lua::Stack::push(L, text);
                haylen::lua::Stack::push(L, size);
                haylen::lua::Stack::push(L, color);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void setDepthTest(bool enabled) noexcept override {
        try {
            // clang-format off
            runMethod("setDepthTest", [&](lua_State* L) {
                haylen::lua::Stack::push(L, enabled);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void pushVec3List(lua_State* L, std::span<const HaylenVec3> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::debug
