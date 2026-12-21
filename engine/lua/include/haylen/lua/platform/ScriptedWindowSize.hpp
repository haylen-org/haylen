// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cf8a01f9ed2d3ba1671b67ab6df4c97300e890566624ba780902d0e169b6f101`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/WindowSizeProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.WindowSize` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person.
class ScriptedWindowSize final : public haylen::platform::WindowSizeProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedWindowSize() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.platform.WindowSize";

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
