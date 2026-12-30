// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `63603f94fbfeeb17df6c55b861513f209cd79237535d81dd1058b820931910ff`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/InputDevice.hpp"
#include "haylen/input/SettingsClient.hpp"
#include "haylen/input/SettingsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::input {

// The provider of the service `haylen.input.Settings` that a Lua table gives, calling the method of the table with the name of each function. The settings of the input, which the app sets for itself and the plugins change while they need them, such as a drawing tool that takes shorter swipes or a game controller with worn sticks that needs a larger dead zone. For each setting the value added last that lasts answers, and the value of the app answers again once none lasts. A setting that the app sets meanwhile becomes the value of the app and answers once the last one that covers it ends.
class ScriptedSettingsProvider final : public haylen::input::SettingsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedSettingsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Settings";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "getValues", "getLastDevice"});
    }

    HaylenHandle add(const haylen::input::SettingsClient::Values& values, HaylenOwner owner) override {
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            pushInputSettingsValues(L, values);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 2, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle values) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, values);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::input::SettingsClient::Values getValues() noexcept override {
        haylen::input::SettingsClient::Values result{};
        try {
            // clang-format off
            runMethod("getValues", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readInputSettingsValues(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::input::InputDevice getLastDevice() noexcept override {
        haylen::input::InputDevice result{};
        try {
            // clang-format off
            runMethod("getLastDevice", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::input::InputDevice>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static void pushInputSettingsGestures(lua_State* L, const haylen::input::SettingsClient::Gestures& value) {
        lua_createtable(L, 0, 20);
        haylen::lua::Stack::push(L, value.hasTapMaxDuration);
        lua_setfield(L, -2, "hasTapMaxDuration");
        haylen::lua::Stack::push(L, value.tapMaxDuration);
        lua_setfield(L, -2, "tapMaxDuration");
        haylen::lua::Stack::push(L, value.hasTapMaxMovement);
        lua_setfield(L, -2, "hasTapMaxMovement");
        haylen::lua::Stack::push(L, value.tapMaxMovement);
        lua_setfield(L, -2, "tapMaxMovement");
        haylen::lua::Stack::push(L, value.hasDoubleTapInterval);
        lua_setfield(L, -2, "hasDoubleTapInterval");
        haylen::lua::Stack::push(L, value.doubleTapInterval);
        lua_setfield(L, -2, "doubleTapInterval");
        haylen::lua::Stack::push(L, value.hasDoubleTapDistance);
        lua_setfield(L, -2, "hasDoubleTapDistance");
        haylen::lua::Stack::push(L, value.doubleTapDistance);
        lua_setfield(L, -2, "doubleTapDistance");
        haylen::lua::Stack::push(L, value.hasDoubleClickInterval);
        lua_setfield(L, -2, "hasDoubleClickInterval");
        haylen::lua::Stack::push(L, value.doubleClickInterval);
        lua_setfield(L, -2, "doubleClickInterval");
        haylen::lua::Stack::push(L, value.hasDoubleClickDistance);
        lua_setfield(L, -2, "hasDoubleClickDistance");
        haylen::lua::Stack::push(L, value.doubleClickDistance);
        lua_setfield(L, -2, "doubleClickDistance");
        haylen::lua::Stack::push(L, value.hasLongPressDuration);
        lua_setfield(L, -2, "hasLongPressDuration");
        haylen::lua::Stack::push(L, value.longPressDuration);
        lua_setfield(L, -2, "longPressDuration");
        haylen::lua::Stack::push(L, value.hasSwipeMinDistance);
        lua_setfield(L, -2, "hasSwipeMinDistance");
        haylen::lua::Stack::push(L, value.swipeMinDistance);
        lua_setfield(L, -2, "swipeMinDistance");
        haylen::lua::Stack::push(L, value.hasSwipeMaxDuration);
        lua_setfield(L, -2, "hasSwipeMaxDuration");
        haylen::lua::Stack::push(L, value.swipeMaxDuration);
        lua_setfield(L, -2, "swipeMaxDuration");
        haylen::lua::Stack::push(L, value.hasMouse);
        lua_setfield(L, -2, "hasMouse");
        haylen::lua::Stack::push(L, value.mouse);
        lua_setfield(L, -2, "mouse");
    }

    static void pushInputSettingsValues(lua_State* L, const haylen::input::SettingsClient::Values& value) {
        lua_createtable(L, 0, 11);
        haylen::lua::Stack::push(L, value.hasGamepadDeadZone);
        lua_setfield(L, -2, "hasGamepadDeadZone");
        haylen::lua::Stack::push(L, value.gamepadDeadZone);
        lua_setfield(L, -2, "gamepadDeadZone");
        haylen::lua::Stack::push(L, value.hasScrollSpeed);
        lua_setfield(L, -2, "hasScrollSpeed");
        haylen::lua::Stack::push(L, value.scrollSpeed);
        lua_setfield(L, -2, "scrollSpeed");
        haylen::lua::Stack::push(L, value.hasMouseAsTouch);
        lua_setfield(L, -2, "hasMouseAsTouch");
        haylen::lua::Stack::push(L, value.mouseAsTouch);
        lua_setfield(L, -2, "mouseAsTouch");
        haylen::lua::Stack::push(L, value.hasTouchAsMouse);
        lua_setfield(L, -2, "hasTouchAsMouse");
        haylen::lua::Stack::push(L, value.touchAsMouse);
        lua_setfield(L, -2, "touchAsMouse");
        pushInputSettingsGestures(L, value.gestures);
        lua_setfield(L, -2, "gestures");
        haylen::lua::Stack::push(L, value.hasTouchResampling);
        lua_setfield(L, -2, "hasTouchResampling");
        haylen::lua::Stack::push(L, value.touchResampling);
        lua_setfield(L, -2, "touchResampling");
    }

    [[nodiscard]] static haylen::input::SettingsClient::Gestures readInputSettingsGestures(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::SettingsClient::Gestures result;
        haylen::lua::ContractValues::readField(L, table, "hasTapMaxDuration", [&] { result.hasTapMaxDuration = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tapMaxDuration", [&] { result.tapMaxDuration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasTapMaxMovement", [&] { result.hasTapMaxMovement = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "tapMaxMovement", [&] { result.tapMaxMovement = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasDoubleTapInterval", [&] { result.hasDoubleTapInterval = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "doubleTapInterval", [&] { result.doubleTapInterval = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasDoubleTapDistance", [&] { result.hasDoubleTapDistance = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "doubleTapDistance", [&] { result.doubleTapDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasDoubleClickInterval", [&] { result.hasDoubleClickInterval = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "doubleClickInterval", [&] { result.doubleClickInterval = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasDoubleClickDistance", [&] { result.hasDoubleClickDistance = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "doubleClickDistance", [&] { result.doubleClickDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasLongPressDuration", [&] { result.hasLongPressDuration = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "longPressDuration", [&] { result.longPressDuration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasSwipeMinDistance", [&] { result.hasSwipeMinDistance = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "swipeMinDistance", [&] { result.swipeMinDistance = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasSwipeMaxDuration", [&] { result.hasSwipeMaxDuration = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "swipeMaxDuration", [&] { result.swipeMaxDuration = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasMouse", [&] { result.hasMouse = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "mouse", [&] { result.mouse = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }

    [[nodiscard]] static haylen::input::SettingsClient::Values readInputSettingsValues(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::input::SettingsClient::Values result;
        haylen::lua::ContractValues::readField(L, table, "hasGamepadDeadZone", [&] { result.hasGamepadDeadZone = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gamepadDeadZone", [&] { result.gamepadDeadZone = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasScrollSpeed", [&] { result.hasScrollSpeed = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "scrollSpeed", [&] { result.scrollSpeed = haylen::lua::Stack::read<float>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasMouseAsTouch", [&] { result.hasMouseAsTouch = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "mouseAsTouch", [&] { result.mouseAsTouch = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasTouchAsMouse", [&] { result.hasTouchAsMouse = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "touchAsMouse", [&] { result.touchAsMouse = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "gestures", [&] { result.gestures = readInputSettingsGestures(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hasTouchResampling", [&] { result.hasTouchResampling = haylen::lua::Stack::read<bool>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "touchResampling", [&] { result.touchResampling = haylen::lua::Stack::read<bool>(L, -1); });
        return result;
    }
};

} // namespace haylen::lua::input
