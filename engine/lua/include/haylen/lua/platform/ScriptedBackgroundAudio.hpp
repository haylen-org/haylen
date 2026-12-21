// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `0d40fd1d7eec5b9052bd2911efd1a95fc52d1448336ca1b3e25e7a9754114e24`.
#pragma once

#include <exception>
#include <string_view>

#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::lua::platform {

// The provider of `haylen.platform.BackgroundAudio` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
class ScriptedBackgroundAudio final : public haylen::platform::BackgroundAudioProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBackgroundAudio() noexcept : ScriptedProvider(kService) {}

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
