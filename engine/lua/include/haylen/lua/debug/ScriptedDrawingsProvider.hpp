// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b3d97e30de99a628a9cf7e51fa41efeceb71298fd424c2ae1010684b07fc8842`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerClient.hpp"
#include "haylen/debug/DrawingsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::debug {

// The provider of the service `haylen.debug.Drawings` that a Lua table gives, calling the method of the table with the name of each function. The debug drawings, which draw over every canvas and view of the app by name while they are on, such as `physics2d` for the bodies of the physics worlds of 2D, `bounds2d` for the outlines of the sprites and `navigation3d` for the navigation meshes of 3D. A drawing is on or off by its name, and the drawers that plugins add draw it.
class ScriptedDrawingsProvider final : public haylen::debug::DrawingsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDrawingsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Drawings";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "enable", "disable", "isEnabled", "toggle", "draw", "drawLabel"});
    }

    HaylenHandle add(std::string_view name, haylen::debug::DrawerClient drawer, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, drawer.getObject(), "haylen.debug.Drawer", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle drawer) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, drawer);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void enable(std::string_view name) noexcept override {
        try {
            // clang-format off
            runMethod("enable", [&](lua_State* L) {
                haylen::lua::Stack::push(L, name);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void disable(std::string_view name) noexcept override {
        try {
            // clang-format off
            runMethod("disable", [&](lua_State* L) {
                haylen::lua::Stack::push(L, name);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] bool isEnabled(std::string_view name) noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isEnabled", [&](lua_State* L) {
                haylen::lua::Stack::push(L, name);
                callMethod(L, 1, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void toggle() noexcept override {
        try {
            // clang-format off
            runMethod("toggle", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void draw(haylen::debug::DebugDrawClient target) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("draw", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, target.getObject(), "haylen.debug.DebugDraw", &lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void drawLabel(haylen::math::Vec2 position, std::string_view text, float size, haylen::math::Color color) noexcept override {
        try {
            // clang-format off
            runMethod("drawLabel", [&](lua_State* L) {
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
};

} // namespace haylen::lua::debug
