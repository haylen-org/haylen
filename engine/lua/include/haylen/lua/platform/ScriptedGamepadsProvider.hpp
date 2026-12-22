// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5aca66d1bede59eed06b4c10861772d99e625c114abf091d6d16c8130698b397`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "haylen/platform/GamepadsProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Gamepads` that a Lua table gives, calling the method of the table with the name of each function. The gamepads of the platform in their slots, with their buttons, sticks, triggers, motion sensors and touchpads, and their rumble. The runtime of a platform provides it where the platform reads gamepads.
class ScriptedGamepadsProvider final : public haylen::platform::GamepadsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGamepadsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Gamepads";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::GamepadsClient::Pads poll() noexcept override {
        results.clear();
        haylen::platform::GamepadsClient::Pads result{};
        try {
            // clang-format off
            runMethod("poll", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformGamepadsPads(L, -1, results);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setMotion(std::span<const bool> sensors) noexcept override {
        try {
            // clang-format off
            runMethod("setMotion", [&](lua_State* L) {
                pushBoolList(L, sensors);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    void rumble(std::uint32_t slot, float low, float high, float seconds) noexcept override {
        try {
            // clang-format off
            runMethod("rumble", [&](lua_State* L) {
                haylen::lua::Stack::push(L, slot);
                haylen::lua::Stack::push(L, low);
                haylen::lua::Stack::push(L, high);
                haylen::lua::Stack::push(L, seconds);
                callMethod(L, 4, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void pushBoolList(lua_State* L, std::span<const bool> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static std::span<const bool> readBoolList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<bool> items = storage.makeItems<bool>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<bool>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static std::span<const float> readF32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<float> items = storage.makeItems<float>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<float>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GamepadsClient::Finger readPlatformGamepadsFinger(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GamepadsClient::Finger result;
        lua_getfield(L, table, "down");
        if (!lua_isnil(L, -1)) {
            result.down = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "touchpad");
        if (!lua_isnil(L, -1)) {
            result.touchpad = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pressure");
        if (!lua_isnil(L, -1)) {
            result.pressure = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformGamepadsFinger> readPlatformGamepadsFingerList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformGamepadsFinger> items = storage.makeItems<HaylenPlatformGamepadsFinger>(count);
        const std::span<haylen::platform::GamepadsClient::Finger> values = storage.makeItems<haylen::platform::GamepadsClient::Finger>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformGamepadsFinger(L, -1);
            items[position] = haylen::platform::GamepadsClient::Finger::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GamepadsClient::Pad readPlatformGamepadsPad(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GamepadsClient::Pad result;
        lua_getfield(L, table, "connected");
        if (!lua_isnil(L, -1)) {
            result.connected = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "labels");
        if (!lua_isnil(L, -1)) {
            result.labels = haylen::lua::Stack::read<haylen::platform::GamepadsClient::Labels>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "vendor");
        if (!lua_isnil(L, -1)) {
            result.vendor = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "product");
        if (!lua_isnil(L, -1)) {
            result.product = haylen::lua::Stack::read<std::uint32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "buttons");
        if (!lua_isnil(L, -1)) {
            result.buttons = readBoolList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "axes");
        if (!lua_isnil(L, -1)) {
            result.axes = readF32List(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "sensors");
        if (!lua_isnil(L, -1)) {
            result.sensors = readBoolList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "readings");
        if (!lua_isnil(L, -1)) {
            result.readings = readBoolList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "acceleration");
        if (!lua_isnil(L, -1)) {
            result.acceleration = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "rotationRate");
        if (!lua_isnil(L, -1)) {
            result.rotationRate = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "attitude");
        if (!lua_isnil(L, -1)) {
            result.attitude = haylen::lua::Stack::read<haylen::math::Quat>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "fingers");
        if (!lua_isnil(L, -1)) {
            result.fingers = readPlatformGamepadsFingerList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformGamepadsPad> readPlatformGamepadsPadList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformGamepadsPad> items = storage.makeItems<HaylenPlatformGamepadsPad>(count);
        const std::span<haylen::platform::GamepadsClient::Pad> values = storage.makeItems<haylen::platform::GamepadsClient::Pad>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformGamepadsPad(L, -1, storage);
            items[position] = haylen::platform::GamepadsClient::Pad::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GamepadsClient::Pads readPlatformGamepadsPads(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GamepadsClient::Pads result;
        lua_getfield(L, table, "slots");
        if (!lua_isnil(L, -1)) {
            result.slots = readPlatformGamepadsPadList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
