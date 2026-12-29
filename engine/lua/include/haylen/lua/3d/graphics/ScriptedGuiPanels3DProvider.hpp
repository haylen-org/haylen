// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `43d6a9fc4d6d31247b867b3f5a21643187bf4b99b871aa707cc24aa313b16942`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/GuiPanels3DClient.hpp"
#include "haylen/3d/graphics/GuiPanels3DProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

// The provider of the service `haylen.graphics3d.GuiPanels3D` that a Lua table gives, calling the method of the table with the name of each function. The panels of 3D worlds that show GUIs, such as the screen of a machine or a menu in the room of the player. A panel is the component `guiPanel3d` of a node, which `haylen.nodes.Trees` adds with its size in meters and moves with its node, and its GUIs mount on the surface of the panel through `haylen.ui.Guis`. The panel hands its surface the pointers that the camera of the view and the hands of XR aim at it.
class ScriptedGuiPanels3DProvider final : public haylen::graphics3d::GuiPanels3DProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGuiPanels3DProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.graphics3d.GuiPanels3D";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"getSurface", "findPoint", "getWorldPoint"});
    }

    [[nodiscard]] HaylenHandle getSurface(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("getSurface", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, node);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::graphics3d::GuiPanels3DClient::Hit findPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec3 origin, haylen::math::Vec3 direction) override {
        haylen::graphics3d::GuiPanels3DClient::Hit result{};
        // clang-format off
        runMethod("findPoint", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, origin);
            haylen::lua::Stack::push(L, direction);
            callMethod(L, 4, 1);
            result = readGraphics3dGuiPanels3DHit(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::math::Vec3 getWorldPoint(std::uint64_t tree, std::uint64_t node, haylen::math::Vec2 point) override {
        haylen::math::Vec3 result{};
        // clang-format off
        runMethod("getWorldPoint", [&](lua_State* L) {
            haylen::lua::Stack::push(L, tree);
            haylen::lua::Stack::push(L, node);
            haylen::lua::Stack::push(L, point);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        });
        // clang-format on
        return result;
    }

  private:
    [[nodiscard]] static haylen::graphics3d::GuiPanels3DClient::Hit readGraphics3dGuiPanels3DHit(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::graphics3d::GuiPanels3DClient::Hit result;
        haylen::lua::ContractValues::readField(L, table, "hit", [&] { result.hit = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "point", [&] { result.point = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::graphics3d
