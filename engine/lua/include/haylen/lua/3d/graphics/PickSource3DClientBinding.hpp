// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `256a9e249cc75d029167cba6edc384f57d7d2c1e049157ea2fcab8b91bb1162c`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/3d/graphics/PickSource3DClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::graphics3d {

// The client of the interface `haylen.graphics3d.PickSource3D` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A source of picks of a plugin, which places the instances that the plugin moves by itself. Every function runs on the frame thread, and only in development, while the inspector picks or shows a selection.
class PickSource3DClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.graphics3d.PickSource3D";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"place", &place},
            {"move", &move},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int place(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::PickSource3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto instance = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto result = client.place(instance);
            pushGraphics3dPickSource3DPlacement(L, result);
            return 1;
        });
        // clang-format on
    }

    static int move(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::graphics3d::PickSource3DClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto instance = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            const auto transform = haylen::lua::Stack::read<haylen::math::Mat4>(L, 3);
            client.move(instance, transform);
            return 0;
        });
        // clang-format on
    }

    static void pushGraphics3dPickSource3DPlacement(lua_State* L, const haylen::graphics3d::PickSource3DClient::Placement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.placed);
        lua_setfield(L, -2, "placed");
        haylen::lua::Stack::push(L, value.movable);
        lua_setfield(L, -2, "movable");
        haylen::lua::Stack::push(L, value.transform);
        lua_setfield(L, -2, "transform");
        haylen::lua::Stack::push(L, value.parent);
        lua_setfield(L, -2, "parent");
    }
};

} // namespace haylen::lua::graphics3d
