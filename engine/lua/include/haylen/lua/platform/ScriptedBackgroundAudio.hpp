// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `96037fa810db3ef2565ba0c991baa2fd9dc196da317928efa89304c7a1e2aca6`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedService.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.BackgroundAudio` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
class ScriptedBackgroundAudio final : public haylen::platform::BackgroundAudioProvider, public haylen::lua::ScriptedService {
  public:
    ScriptedBackgroundAudio() noexcept : ScriptedService(kService) {}

    static constexpr std::string_view kService = "haylen.platform.BackgroundAudio";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] bool isDeclared() noexcept override {
        bool result{};
        try {
            // clang-format off
            runMethod("isDeclared", [&](lua_State* L) {
                callMethod(L, 0, 1);
                result = haylen::lua::Stack::read<bool>(L, -1);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

    void setEnabled(bool value) noexcept override {
        try {
            // clang-format off
            runMethod("setEnabled", [&](lua_State* L) {
                haylen::lua::Stack::push(L, value);
                callMethod(L, 1, 0);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
    }
};

} // namespace haylen::lua::platform
