// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `3025a809ff513cf9e75f970079a40e3263b21a423dd4abdd99d0a37d00bd6348`.
#pragma once

#include <lua.hpp>

#include <string_view>

#include "haylen/core/StartHoldsProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of `haylen.core.StartHolds` that the Lua part of a plugin gives through the table that its plugin file provides under the name of the service, calling the method of the table with the name of each function. The holds of the start of the app: while a hold lasts, the engine and its plugins run frames and the app waits, such as while the content that it needs downloads or a plugin signs in, and the app starts in the first frame after the last hold ends.
class ScriptedStartHolds final : public haylen::core::StartHoldsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStartHolds() noexcept : ScriptedProvider(kService) {}

    static constexpr std::string_view kService = "haylen.core.StartHolds";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void hold(const haylen::core::StartHoldsClient::Options& options) override {
        // clang-format off
        runMethod("hold", [&](lua_State* L) {
            pushStartHoldsOptions(L, options);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushStartHoldsOptions(lua_State* L, const haylen::core::StartHoldsClient::Options& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
    }
};

} // namespace haylen::lua::core
