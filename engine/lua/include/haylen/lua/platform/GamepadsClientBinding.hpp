// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `476c40a2a447cc933bf7ca81ebd8fdda7f7111bd0dd8902b2e8bc1edf318276f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Gamepads` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The gamepads of the platform in their slots, with their buttons, sticks, triggers, motion sensors and touchpads, and their rumble. The runtime of a platform provides it where the platform reads gamepads.
class GamepadsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Gamepads";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"poll", &poll},
            {"setMotion", &setMotion},
            {"rumble", &rumble},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int poll(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::GamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.poll();
            pushPlatformGamepadsPads(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setMotion(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::GamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto sensors = readBoolList(L, 2, storage);
            client.setMotion(sensors);
            return 0;
        });
        // clang-format on
    }

    static int rumble(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::GamepadsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto slot = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto rumble = readPlatformRumble(L, 3);
            client.rumble(slot, rumble);
            return 0;
        });
        // clang-format on
    }

    static void pushBoolList(lua_State* L, std::span<const bool> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushF32List(lua_State* L, std::span<const float> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformGamepadsFinger(lua_State* L, const haylen::platform::GamepadsClient::Finger& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.down);
        lua_setfield(L, -2, "down");
        haylen::lua::Stack::push(L, value.touchpad);
        lua_setfield(L, -2, "touchpad");
        haylen::lua::Stack::push(L, value.position);
        lua_setfield(L, -2, "position");
        haylen::lua::Stack::push(L, value.pressure);
        lua_setfield(L, -2, "pressure");
    }

    static void pushPlatformGamepadsFingerList(lua_State* L, std::span<const HaylenPlatformGamepadsFinger> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformGamepadsFinger(L, haylen::platform::GamepadsClient::Finger::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformGamepadsPad(lua_State* L, const haylen::platform::GamepadsClient::Pad& value) {
        lua_createtable(L, 0, 14);
        haylen::lua::Stack::push(L, value.connected);
        lua_setfield(L, -2, "connected");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.labels);
        lua_setfield(L, -2, "labels");
        haylen::lua::Stack::push(L, value.vendor);
        lua_setfield(L, -2, "vendor");
        haylen::lua::Stack::push(L, value.product);
        lua_setfield(L, -2, "product");
        pushBoolList(L, value.buttons);
        lua_setfield(L, -2, "buttons");
        pushU32List(L, value.presses);
        lua_setfield(L, -2, "presses");
        pushF32List(L, value.axes);
        lua_setfield(L, -2, "axes");
        pushBoolList(L, value.sensors);
        lua_setfield(L, -2, "sensors");
        pushBoolList(L, value.readings);
        lua_setfield(L, -2, "readings");
        haylen::lua::Stack::push(L, value.acceleration);
        lua_setfield(L, -2, "acceleration");
        haylen::lua::Stack::push(L, value.rotationRate);
        lua_setfield(L, -2, "rotationRate");
        haylen::lua::Stack::push(L, value.attitude);
        lua_setfield(L, -2, "attitude");
        pushPlatformGamepadsFingerList(L, value.fingers);
        lua_setfield(L, -2, "fingers");
    }

    static void pushPlatformGamepadsPadList(lua_State* L, std::span<const HaylenPlatformGamepadsPad> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformGamepadsPad(L, haylen::platform::GamepadsClient::Pad::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformGamepadsPads(lua_State* L, const haylen::platform::GamepadsClient::Pads& value) {
        lua_createtable(L, 0, 1);
        pushPlatformGamepadsPadList(L, value.slots);
        lua_setfield(L, -2, "slots");
    }

    static void pushU32List(lua_State* L, std::span<const uint32_t> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static std::span<const bool> readBoolList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<bool> items = storage.makeItems<bool>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<bool>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::Rumble readPlatformRumble(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Rumble result;
        haylen::lua::ContractValues::readField(L, table, "low", [&] { result.low = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "high", [&] { result.high = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "duration", [&] { result.duration = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::platform
