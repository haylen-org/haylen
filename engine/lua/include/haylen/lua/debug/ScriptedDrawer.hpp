// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `304fc09a41ba633fc381d43dfe5f9c9c606c08c287656210553cc8a4f837e482`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.Drawer` that a Lua table gives, calling the method of the table with the name of each function. A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on.
class ScriptedDrawer final : public haylen::debug::DrawerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDrawer() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Drawer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void draw(haylen::debug::DebugDrawClient target) override {
        haylen::lua::ContractValues::Lent lent;
        // clang-format off
        runMethod("draw", [&](lua_State* L) {
            haylen::lua::ContractValues::pushObject(L, target.getObject(), "haylen.debug.DebugDraw", &lent);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::debug
