// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a803aa2fbb5c76b181577a378bd466b8b464be60da5bc35b93b8cb7e8fc79b5e`.
#pragma once

#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "haylen/platform/GamepadsProvider.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.Gamepads` that a Lua table gives, calling the method of the table with the name of each function. The gamepads of the platform in their slots, with their buttons, sticks, triggers, motion sensors and touchpads, and their rumble. The runtime of a platform provides it where the platform reads gamepads.
class ScriptedGamepadsProvider final : public haylen::platform::GamepadsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedGamepadsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.Gamepads";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"poll", "setMotion", "rumble"});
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

    void rumble(std::uint32_t slot, const haylen::platform::Rumble& rumble) override {
        // clang-format off
        runMethod("rumble", [&](lua_State* L) {
            haylen::lua::Stack::push(L, slot);
            pushPlatformRumble(L, rumble);
            callMethod(L, 2, 0);
        });
        // clang-format on
    }

  private:
    static void pushBoolList(lua_State* L, std::span<const bool> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, items[position]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformRumble(lua_State* L, const haylen::platform::Rumble& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.low);
        lua_setfield(L, -2, "low");
        haylen::lua::Stack::push(L, value.high);
        lua_setfield(L, -2, "high");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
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

    [[nodiscard]] static std::span<const float> readF32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<float> items = storage.makeItems<float>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<float>(L, -1); });
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GamepadsClient::Finger readPlatformGamepadsFinger(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GamepadsClient::Finger result;
        haylen::lua::ContractValues::readField(L, table, "down", [&] { result.down = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "touchpad", [&] { result.touchpad = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "pressure", [&] { result.pressure = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformGamepadsFinger> readPlatformGamepadsFingerList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformGamepadsFinger> items = storage.makeItems<HaylenPlatformGamepadsFinger>(count);
        const std::span<haylen::platform::GamepadsClient::Finger> values = storage.makeItems<haylen::platform::GamepadsClient::Finger>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformGamepadsFinger(L, -1); });
            items[position] = haylen::platform::GamepadsClient::Finger::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GamepadsClient::Pad readPlatformGamepadsPad(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GamepadsClient::Pad result;
        haylen::lua::ContractValues::readField(L, table, "connected", [&] { result.connected = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "name", [&] { result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "labels", [&] { result.labels = haylen::lua::Stack::read<haylen::platform::GamepadLabels>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "vendor", [&] { result.vendor = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "product", [&] { result.product = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "buttons", [&] { result.buttons = readBoolList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "presses", [&] { result.presses = readU32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "axes", [&] { result.axes = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "sensors", [&] { result.sensors = readBoolList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "readings", [&] { result.readings = readBoolList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "acceleration", [&] { result.acceleration = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "rotationRate", [&] { result.rotationRate = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "attitude", [&] { result.attitude = haylen::lua::Stack::read<haylen::math::Quat>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "fingers", [&] { result.fingers = readPlatformGamepadsFingerList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformGamepadsPad> readPlatformGamepadsPadList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformGamepadsPad> items = storage.makeItems<HaylenPlatformGamepadsPad>(count);
        const std::span<haylen::platform::GamepadsClient::Pad> values = storage.makeItems<haylen::platform::GamepadsClient::Pad>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readPlatformGamepadsPad(L, -1, storage); });
            items[position] = haylen::platform::GamepadsClient::Pad::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::GamepadsClient::Pads readPlatformGamepadsPads(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::GamepadsClient::Pads result;
        haylen::lua::ContractValues::readField(L, table, "slots", [&] { result.slots = readPlatformGamepadsPadList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        }
        return items;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
