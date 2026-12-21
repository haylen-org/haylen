// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `01bb8cbb8c9153c2ce234e5e182cec93e424d8409d9dfcb79cb244497abcb08f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"

namespace haylen::lua::debug {

// The client of the interface `haylen.debug.DebugDraw` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. Each renderer implements it for what it draws into, and the drawings hand it to every drawer of a drawing that is on.
class DebugDrawClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.debug.DebugDraw";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 11> methods{{
            {"getDestination", &getDestination},
            {"getUnitSize", &getUnitSize},
            {"drawLine", &drawLine},
            {"drawPolyline", &drawPolyline},
            {"drawOutline", &drawOutline},
            {"drawCircle", &drawCircle},
            {"drawRing", &drawRing},
            {"drawArc", &drawArc},
            {"drawText", &drawText},
            {"setDepthTest", &setDepthTest},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getDestination(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getDestination();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getUnitSize(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getUnitSize();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int drawLine(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto from = haylen::lua::Stack::read<haylen::math::Vec3>(L, 2);
            const auto to = haylen::lua::Stack::read<haylen::math::Vec3>(L, 3);
            const auto thickness = haylen::lua::Stack::read<float>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            client.drawLine(from, to, thickness, color);
            return 0;
        });
        // clang-format on
    }

    static int drawPolyline(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto points = readVec3List(L, 2, storage);
            const auto thickness = haylen::lua::Stack::read<float>(L, 3);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.drawPolyline(points, thickness, color);
            return 0;
        });
        // clang-format on
    }

    static int drawOutline(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto points = readVec3List(L, 2, storage);
            const auto thickness = haylen::lua::Stack::read<float>(L, 3);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.drawOutline(points, thickness, color);
            return 0;
        });
        // clang-format on
    }

    static int drawCircle(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto center = haylen::lua::Stack::read<haylen::math::Vec3>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 4);
            client.drawCircle(center, radius, color);
            return 0;
        });
        // clang-format on
    }

    static int drawRing(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto center = haylen::lua::Stack::read<haylen::math::Vec3>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            const auto thickness = haylen::lua::Stack::read<float>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            client.drawRing(center, radius, thickness, color);
            return 0;
        });
        // clang-format on
    }

    static int drawArc(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto center = haylen::lua::Stack::read<haylen::math::Vec3>(L, 2);
            const auto radius = haylen::lua::Stack::read<float>(L, 3);
            const auto thickness = haylen::lua::Stack::read<float>(L, 4);
            const auto startAngle = haylen::lua::Stack::read<float>(L, 5);
            const auto endAngle = haylen::lua::Stack::read<float>(L, 6);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 7);
            client.drawArc(center, radius, thickness, startAngle, endAngle, color);
            return 0;
        });
        // clang-format on
    }

    static int drawText(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto position = haylen::lua::Stack::read<haylen::math::Vec3>(L, 2);
            const auto text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto size = haylen::lua::Stack::read<float>(L, 4);
            const auto color = haylen::lua::Stack::read<haylen::math::Color>(L, 5);
            client.drawText(position, text, size, color);
            return 0;
        });
        // clang-format on
    }

    static int setDepthTest(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::debug::DebugDrawClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto enabled = haylen::lua::Stack::read<bool>(L, 2);
            client.setDepthTest(enabled);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const HaylenVec3> readVec3List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec3> items = storage.makeItems<HaylenVec3>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec3>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::debug
