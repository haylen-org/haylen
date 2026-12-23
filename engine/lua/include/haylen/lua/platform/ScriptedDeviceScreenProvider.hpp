// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ceac89a1914bf931cbdc602175848b564a5f4976799658999fa3396a5064848f`.
#pragma once

#include <array>
#include <cstddef>
#include <exception>
#include <lua.hpp>
#include <span>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/AnswerState.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/DeviceScreenProvider.hpp"
#include "haylen/platform/EdgeInsets.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.DeviceScreen` that a Lua table gives, calling the method of the table with the name of each function. What the screen of a phone, a tablet, a watch or a TV holds around the app: the safe area, the orientation and its lock, the status bar, the gestures of the system at its edges, a fold, cutouts, a round shape and the ambient mode. The runtime of a platform provides it where its screen has any of them.
class ScriptedDeviceScreenProvider final : public haylen::platform::DeviceScreenProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDeviceScreenProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.DeviceScreen";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::platform::EdgeInsets getSafeAreaInsets() noexcept override {
        haylen::platform::EdgeInsets result{};
        try {
            // clang-format off
            runMethod("getSafeAreaInsets", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformEdgeInsets(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Orientation getOrientation() noexcept override {
        haylen::platform::DeviceScreenClient::Orientation result{};
        try {
            // clang-format off
            runMethod("getOrientation", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<haylen::platform::DeviceScreenClient::Orientation>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void lockOrientation(haylen::platform::DeviceScreenClient::Orientation orientation, HaylenCallback answer) override {
        // clang-format off
        runMethod("lockOrientation", [&](lua_State* L) {
            haylen::lua::Stack::push(L, orientation);
            haylen::lua::ContractValues::pushCallback(L, answer, &callPlatformAnswer);
            callCompleting(L, "lockOrientation", 2, kPlatformAnswerFailure);
        });
        // clang-format on
    }

    void setStatusBar(haylen::platform::DeviceScreenClient::StatusBar value) noexcept override {
        try {
            // clang-format off
            runMethod("setStatusBar", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] float getStatusBarHeight() noexcept override {
        float result{};
        try {
            // clang-format off
            runMethod("getStatusBarHeight", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<float>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setSystemGestures(haylen::platform::DeviceScreenClient::SystemGestures value) noexcept override {
        try {
            // clang-format off
            runMethod("setSystemGestures", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Fold getFold() noexcept override {
        haylen::platform::DeviceScreenClient::Fold result{};
        try {
            // clang-format off
            runMethod("getFold", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformDeviceScreenFold(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Cutouts getCutouts() noexcept override {
        results.clear();
        haylen::platform::DeviceScreenClient::Cutouts result{};
        try {
            // clang-format off
            runMethod("getCutouts", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformDeviceScreenCutouts(L, -1, results);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isRound() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isRound", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] haylen::platform::DeviceScreenClient::Ambient getAmbient() noexcept override {
        haylen::platform::DeviceScreenClient::Ambient result{};
        try {
            // clang-format off
            runMethod("getAmbient", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = readPlatformDeviceScreenAmbient(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  private:
    static constexpr std::array<std::string_view, 2> kPlatformAnswerFailureStates{"denied", "unsupported"};
    static constexpr FailedAnswer kPlatformAnswerFailure{.holder = nullptr, .state = "state", .states = kPlatformAnswerFailureStates, .message = "message", .data = "missing"};

    static void callPlatformAnswer(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::platform::Answer value = readPlatformAnswer(L, index, storage);
        const HaylenPlatformAnswer converted = haylen::platform::Answer::toC(value);
        callback.invoke(converted.header);
    }

    [[nodiscard]] static haylen::platform::Answer readPlatformAnswer(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::Answer result;
        lua_getfield(L, table, "state");
        if (!lua_isnil(L, -1)) {
            result.state = haylen::lua::Stack::read<haylen::platform::AnswerState>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "missing");
        if (!lua_isnil(L, -1)) {
            result.missing = readPlatformAnswerRequirementList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "message");
        if (!lua_isnil(L, -1)) {
            result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::AnswerRequirement readPlatformAnswerRequirement(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::AnswerRequirement result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "file");
        if (!lua_isnil(L, -1)) {
            result.file = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "snippet");
        if (!lua_isnil(L, -1)) {
            result.snippet = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenPlatformAnswerRequirement> readPlatformAnswerRequirementList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenPlatformAnswerRequirement> items = storage.makeItems<HaylenPlatformAnswerRequirement>(count);
        const std::span<haylen::platform::AnswerRequirement> values = storage.makeItems<haylen::platform::AnswerRequirement>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readPlatformAnswerRequirement(L, -1, storage);
            items[position] = haylen::platform::AnswerRequirement::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::platform::DeviceScreenClient::Ambient readPlatformDeviceScreenAmbient(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DeviceScreenClient::Ambient result;
        lua_getfield(L, table, "active");
        if (!lua_isnil(L, -1)) {
            result.active = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "lowBit");
        if (!lua_isnil(L, -1)) {
            result.lowBit = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "burnInProtection");
        if (!lua_isnil(L, -1)) {
            result.burnInProtection = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::DeviceScreenClient::Cutouts readPlatformDeviceScreenCutouts(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DeviceScreenClient::Cutouts result;
        lua_getfield(L, table, "areas");
        if (!lua_isnil(L, -1)) {
            result.areas = readRectList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::DeviceScreenClient::Fold readPlatformDeviceScreenFold(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DeviceScreenClient::Fold result;
        lua_getfield(L, table, "present");
        if (!lua_isnil(L, -1)) {
            result.present = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "bounds");
        if (!lua_isnil(L, -1)) {
            result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "axis");
        if (!lua_isnil(L, -1)) {
            result.axis = haylen::lua::Stack::read<haylen::platform::DeviceScreenClient::FoldAxis>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "state");
        if (!lua_isnil(L, -1)) {
            result.state = haylen::lua::Stack::read<haylen::platform::DeviceScreenClient::FoldState>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "separating");
        if (!lua_isnil(L, -1)) {
            result.separating = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "occluding");
        if (!lua_isnil(L, -1)) {
            result.occluding = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::EdgeInsets readPlatformEdgeInsets(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::EdgeInsets result;
        lua_getfield(L, table, "left");
        if (!lua_isnil(L, -1)) {
            result.left = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "top");
        if (!lua_isnil(L, -1)) {
            result.top = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "right");
        if (!lua_isnil(L, -1)) {
            result.right = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "bottom");
        if (!lua_isnil(L, -1)) {
            result.bottom = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenRect> readRectList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenRect> items = storage.makeItems<HaylenRect>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::platform
