// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `a272f480cc9a9e331ff32c8059e7700b623d9bdda16e61c9ede33fa3292fcf79`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/TurnScreenClient.hpp"
#include "haylen/platform/TurnScreenProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.TurnScreen` that a Lua table gives, calling the method of the table with the name of each function. The screen that asks the person to turn the device, on a platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS always does and Android does on large screens. While the system leaves the shape of the window free, the engine fits the design of an app of one orientation into a window of the other shape, and covers the window with this screen while such a window fills its screen, where only turning the device gives the app its shape.
class ScriptedTurnScreen final : public haylen::platform::TurnScreenProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedTurnScreen() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.TurnScreen";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] bool isWindowShapeFree() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isWindowShapeFree", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    [[nodiscard]] bool isWindowFillingScreen() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isWindowFillingScreen", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void show(const haylen::platform::TurnScreenClient::Request& request) override {
        // clang-format off
        runMethod("show", [&](lua_State* L) {
            pushPlatformTurnScreenRequest(L, request);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    void hide() noexcept override {
        try {
            // clang-format off
            runMethod("hide", [&](lua_State* L) {
                callMethod(L, 0, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }

  private:
    static void pushPlatformTurnScreenRequest(lua_State* L, const haylen::platform::TurnScreenClient::Request& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.orientation);
        lua_setfield(L, -2, "orientation");
        haylen::lua::Stack::push(L, value.background);
        lua_setfield(L, -2, "background");
        haylen::lua::Stack::push(L, value.darkBackground);
        lua_setfield(L, -2, "darkBackground");
    }
};

} // namespace haylen::lua::platform
