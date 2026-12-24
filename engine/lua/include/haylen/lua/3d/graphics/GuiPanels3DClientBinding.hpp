// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5f55a502c5760adf10f0e16ea4bd96931d86694bc8adad3db7e4e59876c6106e`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/graphics/GuiPanels3DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

// The client of the service `haylen.graphics3d.GuiPanels3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The panels of 3D worlds that show GUIs, such as the screen of a machine or a menu in the room of the player. A panel is the component `guiPanel3d` of a node, which `haylen.nodes.Trees` adds with its size in meters and moves with its node, and its GUIs mount on the surface of the panel through `haylen.ui.Guis`. The panel hands its surface the pointers that the camera of the view and the hands of XR aim at it.
class GuiPanels3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.GuiPanels3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getSurface", &getSurface},
            {"findPoint", &findPoint},
            {"getWorldPoint", &getWorldPoint},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getSurface(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::GuiPanels3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            const auto result = client.getSurface(tree, node, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int findPoint(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::GuiPanels3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto origin = haylen::lua::Stack::read<haylen::math::Vec3>(L, 4);
            const auto direction = haylen::lua::Stack::read<haylen::math::Vec3>(L, 5);
            const auto result = client.findPoint(tree, node, origin, direction);
            pushGraphics3dGuiPanels3DHit(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getWorldPoint(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::GuiPanels3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto tree = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            const auto node = haylen::lua::Stack::read<std::uint64_t>(L, 3);
            const auto point = haylen::lua::Stack::read<haylen::math::Vec2>(L, 4);
            const auto result = client.getWorldPoint(tree, node, point);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushGraphics3dGuiPanels3DHit(lua_State* L, const haylen::graphics3d::GuiPanels3DClient::Hit& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.hit);
        lua_setfield(L, -2, "hit");
        haylen::lua::Stack::push(L, value.point);
        lua_setfield(L, -2, "point");
    }
};

} // namespace haylen::lua::graphics3d
