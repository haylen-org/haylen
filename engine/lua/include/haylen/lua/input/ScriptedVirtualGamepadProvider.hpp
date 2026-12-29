// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `135d6a3a8b5fa2c01ddbd3bf664b44f9ae3a129432d0ea062546669a89a56b59`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/VirtualGamepadProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::lua::input {

// The provider of the interface `haylen.input.VirtualGamepad` that a Lua table gives, calling the method of the table with the name of each function. A virtual gamepad that a plugin adds, which receives the rumbles that the app sends it.
class ScriptedVirtualGamepadProvider final : public haylen::input::VirtualGamepadProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedVirtualGamepadProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.VirtualGamepad";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"rumble"});
    }

    void rumble(const haylen::platform::Rumble& rumble) override {
        // clang-format off
        runMethod("rumble", [&](lua_State* L) {
            pushPlatformRumble(L, rumble);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushPlatformRumble(lua_State* L, const haylen::platform::Rumble& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.low);
        lua_setfield(L, -2, "low");
        haylen::lua::Stack::push(L, value.high);
        lua_setfield(L, -2, "high");
        haylen::lua::Stack::push(L, value.duration);
        lua_setfield(L, -2, "duration");
    }
};

} // namespace haylen::lua::input
