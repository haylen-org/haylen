// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1a9ef4cf125f12a5cb6b4cfb9fd52c793913f9660d9c36f1b6a4e3cb7cfa7ee0`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BackgroundAudioProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.BackgroundAudio` that a Lua table gives, calling the method of the table with the name of each function. The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full.
class ScriptedBackgroundAudioProvider final : public haylen::platform::BackgroundAudioProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBackgroundAudioProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.BackgroundAudio";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"isDeclared", "setEnabled"});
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
