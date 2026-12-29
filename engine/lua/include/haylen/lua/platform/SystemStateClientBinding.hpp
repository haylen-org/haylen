// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2db25903899276381fac20dc0baf54f9334726beba879416fafd7ad96a57743f`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/AccessibilityClient.hpp"
#include "haylen/platform/SystemStateClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.SystemState` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What the system tells the engine whenever it changes, which the runtime of every platform reports from any thread and the engine reads on the frame thread: the theme, the battery, the power saving mode, the thermal state, the time zone, the languages of the person and the accessibility settings, which belong to the process so every app that starts reads the last report, and the memory warnings, the links that open the app and the actions of the screen reader. The plugin of the runtime provides it.
class SystemStateClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.SystemState";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 22> methods{{
            {"setTheme", &setTheme}, {"setBattery", &setBattery}, {"setPowerSaving", &setPowerSaving}, {"setThermalState", &setThermalState}, {"setTimeZone", &setTimeZone}, {"setLanguages", &setLanguages}, {"setAccessibilitySettings", &setAccessibilitySettings}, {"raiseMemoryWarning", &raiseMemoryWarning}, {"receiveLink", &receiveLink}, {"moveFileDrag", &moveFileDrag}, {"leaveFileDrag", &leaveFileDrag}, {"receiveFileDrop", &receiveFileDrop}, {"performAccessibility", &performAccessibility}, {"getRevision", &getRevision}, {"getTheme", &getTheme}, {"getBattery", &getBattery}, {"getPowerSaving", &getPowerSaving}, {"getThermalState", &getThermalState}, {"getTimeZone", &getTimeZone}, {"getLanguages", &getLanguages}, {"getAccessibilitySettings", &getAccessibilitySettings}, {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setTheme(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto theme = haylen::lua::Stack::read<haylen::platform::SystemStateClient::Theme>(L, 2);
            client.setTheme(theme);
            return 0;
        });
        // clang-format on
    }

    static int setBattery(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto battery = readPlatformSystemStateBattery(L, 2);
            client.setBattery(battery);
            return 0;
        });
        // clang-format on
    }

    static int setPowerSaving(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto mode = haylen::lua::Stack::read<haylen::platform::SystemStateClient::PowerSaving>(L, 2);
            client.setPowerSaving(mode);
            return 0;
        });
        // clang-format on
    }

    static int setThermalState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto state = haylen::lua::Stack::read<haylen::platform::SystemStateClient::ThermalState>(L, 2);
            client.setThermalState(state);
            return 0;
        });
        // clang-format on
    }

    static int setTimeZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto zone = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.setTimeZone(zone);
            return 0;
        });
        // clang-format on
    }

    static int setLanguages(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto languages = readPlatformSystemStateLanguages(L, 2, storage);
            client.setLanguages(languages);
            return 0;
        });
        // clang-format on
    }

    static int setAccessibilitySettings(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto settings = readPlatformSystemStateAccessibilitySettings(L, 2, storage);
            client.setAccessibilitySettings(settings);
            return 0;
        });
        // clang-format on
    }

    static int raiseMemoryWarning(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto level = haylen::lua::Stack::read<haylen::platform::SystemStateClient::MemoryLevel>(L, 2);
            client.raiseMemoryWarning(level);
            return 0;
        });
        // clang-format on
    }

    static int receiveLink(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto url = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.receiveLink(url);
            return 0;
        });
        // clang-format on
    }

    static int moveFileDrag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto position = haylen::lua::Stack::read<haylen::math::Vec2>(L, 2);
            client.moveFileDrag(position);
            return 0;
        });
        // clang-format on
    }

    static int leaveFileDrag(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.leaveFileDrag();
            return 0;
        });
        // clang-format on
    }

    static int receiveFileDrop(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto drop = readPlatformSystemStateFileDrop(L, 2, storage);
            client.receiveFileDrop(drop);
            return 0;
        });
        // clang-format on
    }

    static int performAccessibility(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto action = readPlatformSystemStateAccessibilityAction(L, 2, storage);
            client.performAccessibility(action);
            return 0;
        });
        // clang-format on
    }

    static int getRevision(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getRevision();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTheme(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTheme();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getBattery(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getBattery();
            pushPlatformSystemStateBattery(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getPowerSaving(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getPowerSaving();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getThermalState(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getThermalState();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getTimeZone(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getTimeZone();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getLanguages(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getLanguages();
            pushPlatformSystemStateLanguages(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getAccessibilitySettings(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SystemStateClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getAccessibilitySettings();
            pushPlatformSystemStateAccessibilitySettings(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushColorList(lua_State* L, std::span<const HaylenColor> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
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

    static void pushPlatformSystemStateAccessibilitySettings(lua_State* L, const haylen::platform::SystemStateClient::AccessibilitySettings& value) {
        lua_createtable(L, 0, 10);
        haylen::lua::Stack::push(L, value.textScale);
        lua_setfield(L, -2, "textScale");
        pushF32List(L, value.textSizes);
        lua_setfield(L, -2, "textSizes");
        haylen::lua::Stack::push(L, value.reducedMotion);
        lua_setfield(L, -2, "reducedMotion");
        haylen::lua::Stack::push(L, value.highContrast);
        lua_setfield(L, -2, "highContrast");
        haylen::lua::Stack::push(L, value.reducedTransparency);
        lua_setfield(L, -2, "reducedTransparency");
        haylen::lua::Stack::push(L, value.screenReader);
        lua_setfield(L, -2, "screenReader");
        pushColorList(L, value.colors);
        lua_setfield(L, -2, "colors");
        haylen::lua::Stack::push(L, value.doubleClickInterval);
        lua_setfield(L, -2, "doubleClickInterval");
        haylen::lua::Stack::push(L, value.doubleTapInterval);
        lua_setfield(L, -2, "doubleTapInterval");
        haylen::lua::Stack::push(L, value.longPressDuration);
        lua_setfield(L, -2, "longPressDuration");
    }

    static void pushPlatformSystemStateBattery(lua_State* L, const haylen::platform::SystemStateClient::Battery& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.charging);
        lua_setfield(L, -2, "charging");
        haylen::lua::Stack::push(L, value.hasLevel);
        lua_setfield(L, -2, "hasLevel");
        haylen::lua::Stack::push(L, value.level);
        lua_setfield(L, -2, "level");
    }

    static void pushPlatformSystemStateLanguages(lua_State* L, const haylen::platform::SystemStateClient::Languages& value) {
        lua_createtable(L, 0, 1);
        pushStringList(L, value.tags);
        lua_setfield(L, -2, "tags");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static std::span<const HaylenColor> readColorList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenColor> items = storage.makeItems<HaylenColor>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Color>(L, -1)); });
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

    [[nodiscard]] static haylen::platform::SystemStateClient::AccessibilityAction readPlatformSystemStateAccessibilityAction(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemStateClient::AccessibilityAction result;
        haylen::lua::ContractValues::readField(L, table, "element", [&] { result.element = haylen::lua::Stack::read<std::uint64_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "action", [&] { result.action = haylen::lua::Stack::read<haylen::platform::AccessibilityClient::Action>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "selectionStart", [&] { result.selectionStart = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "selectionEnd", [&] { result.selectionEnd = haylen::lua::Stack::read<std::uint32_t>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "text", [&] { result.text = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static haylen::platform::SystemStateClient::AccessibilitySettings readPlatformSystemStateAccessibilitySettings(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemStateClient::AccessibilitySettings result;
        haylen::lua::ContractValues::readField(L, table, "textScale", [&] { result.textScale = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "textSizes", [&] { result.textSizes = readF32List(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "reducedMotion", [&] { result.reducedMotion = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "highContrast", [&] { result.highContrast = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "reducedTransparency", [&] { result.reducedTransparency = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "screenReader", [&] { result.screenReader = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "colors", [&] { result.colors = readColorList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "doubleClickInterval", [&] { result.doubleClickInterval = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "doubleTapInterval", [&] { result.doubleTapInterval = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "longPressDuration", [&] { result.longPressDuration = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::SystemStateClient::Battery readPlatformSystemStateBattery(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemStateClient::Battery result;
        haylen::lua::ContractValues::readField(L, table, "state", [&] { result.state = haylen::lua::Stack::read<haylen::platform::SystemStateClient::BatteryState>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "charging", [&] { result.charging = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasLevel", [&] { result.hasLevel = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "level", [&] { result.level = haylen::lua::Stack::read<float>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::SystemStateClient::FileDrop readPlatformSystemStateFileDrop(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemStateClient::FileDrop result;
        haylen::lua::ContractValues::readField(L, table, "paths", [&] { result.paths = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "position", [&] { result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::platform::SystemStateClient::Languages readPlatformSystemStateLanguages(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SystemStateClient::Languages result;
        haylen::lua::ContractValues::readField(L, table, "tags", [&] { result.tags = readStringList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }
};

} // namespace haylen::lua::platform
