// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `c6648d53a2edc0f1ecd66a6d24afe587815435f6b39f745c0e8565b32517af38`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/debug/DrawerProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.Drawer` that a Lua table gives, calling the method of the table with the name of each function. A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on.
class ScriptedDrawerProvider final : public haylen::debug::DrawerProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDrawerProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Drawer";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"draw"});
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
