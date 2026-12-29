// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `bbb83a5d330ce04e9b81f21acc0b3d8d36420f2ae1df88bc2b40c8076870ffef`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Answer.hpp"
#include "haylen/platform/AnswerRequirement.hpp"
#include "haylen/platform/DeviceScreenClient.hpp"
#include "haylen/platform/EdgeInsets.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.DeviceScreen` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. What the screen of a phone, a tablet, a watch or a TV holds around the app: the safe area, the orientation and its lock, the status bar, the gestures of the system at its edges, a fold, cutouts, a round shape and the ambient mode. The runtime of a platform provides it where its screen has any of them.
class DeviceScreenClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.DeviceScreen";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 12> methods{{
            {"getSafeAreaInsets", &getSafeAreaInsets},
            {"getOrientation", &getOrientation},
            {"lockOrientation", &lockOrientation},
            {"setStatusBar", &setStatusBar},
            {"getStatusBarHeight", &getStatusBarHeight},
            {"setNavigationBarVisible", &setNavigationBarVisible},
            {"setSystemGestures", &setSystemGestures},
            {"getFold", &getFold},
            {"getCutouts", &getCutouts},
            {"isRound", &isRound},
            {"getAmbient", &getAmbient},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getSafeAreaInsets(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getSafeAreaInsets();
            pushPlatformEdgeInsets(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getOrientation(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getOrientation();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int lockOrientation(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto orientation = haylen::lua::Stack::read<haylen::platform::DeviceScreenClient::Orientation>(L, 2);
            const auto answer = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformAnswer, storage);
            storage.handCallbacks();
            client.lockOrientation(orientation, answer);
            return 0;
        });
        // clang-format on
    }

    static int setStatusBar(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<haylen::platform::DeviceScreenClient::StatusBar>(L, 2);
            client.setStatusBar(value);
            return 0;
        });
        // clang-format on
    }

    static int getStatusBarHeight(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getStatusBarHeight();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int setNavigationBarVisible(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<bool>(L, 2);
            client.setNavigationBarVisible(value);
            return 0;
        });
        // clang-format on
    }

    static int setSystemGestures(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto value = haylen::lua::Stack::read<haylen::platform::DeviceScreenClient::SystemGestures>(L, 2);
            client.setSystemGestures(value);
            return 0;
        });
        // clang-format on
    }

    static int getFold(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getFold();
            pushPlatformDeviceScreenFold(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCutouts(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getCutouts();
            pushPlatformDeviceScreenCutouts(L, result);
            return 1;
        });
        // clang-format on
    }

    static int isRound(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.isRound();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getAmbient(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DeviceScreenClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getAmbient();
            pushPlatformDeviceScreenAmbient(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformAnswer(lua_State* L, const void* value) {
        pushPlatformAnswer(L, haylen::core::ContractStruct::read<haylen::platform::Answer>(value));
    }

    static void pushPlatformAnswer(lua_State* L, const haylen::platform::Answer& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        pushPlatformAnswerRequirementList(L, value.missing);
        lua_setfield(L, -2, "missing");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    static void pushPlatformAnswerRequirement(lua_State* L, const haylen::platform::AnswerRequirement& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.file);
        lua_setfield(L, -2, "file");
        haylen::lua::Stack::push(L, value.snippet);
        lua_setfield(L, -2, "snippet");
    }

    static void pushPlatformAnswerRequirementList(lua_State* L, std::span<const HaylenPlatformAnswerRequirement> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            pushPlatformAnswerRequirement(L, haylen::platform::AnswerRequirement::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    static void pushPlatformDeviceScreenAmbient(lua_State* L, const haylen::platform::DeviceScreenClient::Ambient& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.active);
        lua_setfield(L, -2, "active");
        haylen::lua::Stack::push(L, value.lowBit);
        lua_setfield(L, -2, "lowBit");
        haylen::lua::Stack::push(L, value.burnInProtection);
        lua_setfield(L, -2, "burnInProtection");
    }

    static void pushPlatformDeviceScreenCutouts(lua_State* L, const haylen::platform::DeviceScreenClient::Cutouts& value) {
        lua_createtable(L, 0, 1);
        pushRectList(L, value.areas);
        lua_setfield(L, -2, "areas");
    }

    static void pushPlatformDeviceScreenFold(lua_State* L, const haylen::platform::DeviceScreenClient::Fold& value) {
        lua_createtable(L, 0, 6);
        haylen::lua::Stack::push(L, value.present);
        lua_setfield(L, -2, "present");
        haylen::lua::Stack::push(L, value.bounds);
        lua_setfield(L, -2, "bounds");
        haylen::lua::Stack::push(L, value.axis);
        lua_setfield(L, -2, "axis");
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.separating);
        lua_setfield(L, -2, "separating");
        haylen::lua::Stack::push(L, value.occluding);
        lua_setfield(L, -2, "occluding");
    }

    static void pushPlatformEdgeInsets(lua_State* L, const haylen::platform::EdgeInsets& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.left);
        lua_setfield(L, -2, "left");
        haylen::lua::Stack::push(L, value.top);
        lua_setfield(L, -2, "top");
        haylen::lua::Stack::push(L, value.right);
        lua_setfield(L, -2, "right");
        haylen::lua::Stack::push(L, value.bottom);
        lua_setfield(L, -2, "bottom");
    }

    static void pushRectList(lua_State* L, std::span<const HaylenRect> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::platform
