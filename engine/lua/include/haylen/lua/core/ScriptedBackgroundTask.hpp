// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `489cd4d461c9aafa1b975c6b39280f8e620b8c7952498402f5b613a4502b5716`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/BackgroundTaskProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the interface `haylen.core.BackgroundTask` that a Lua table gives, calling the method of the table with the name of each function. A task that the system runs the app for in the background, which the plugin that scheduled it starts, and which tells the system how the app finished it.
class ScriptedBackgroundTask final : public haylen::core::BackgroundTaskProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBackgroundTask() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.BackgroundTask";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void finish(bool succeeded) override {
        // clang-format off
        runMethod("finish", [&](lua_State* L) {
            haylen::lua::Stack::push(L, succeeded);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::core
