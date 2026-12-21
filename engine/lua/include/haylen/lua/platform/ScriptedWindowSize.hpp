// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `2e6414e35f39b9488b5847e1914ce5bf772fa2dc962bf9cd2a5cf8f23c167459`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/WindowSizeProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.WindowSize` that a Lua table gives, calling the method of the table with the name of each function. The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person.
class ScriptedWindowSize final : public haylen::platform::WindowSizeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWindowSize() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.WindowSize";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void requestSize(haylen::math::Vec2 points) noexcept override {
        try {
            // clang-format off
            runMethod("requestSize", [&](lua_State* L) {
                haylen::lua::Stack::push(L, points);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }
};

} // namespace haylen::lua::platform
