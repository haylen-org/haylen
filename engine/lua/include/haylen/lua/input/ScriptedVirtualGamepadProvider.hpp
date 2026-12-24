// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `7d038efafe9adcc96e65494ff34e0d1a341315d34ef7e39396ab06fe4f8dda3d`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/VirtualGamepadProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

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

    void rumble(float low, float high, float seconds) override {
        // clang-format off
        runMethod("rumble", [&](lua_State* L) {
            haylen::lua::Stack::push(L, low);
            haylen::lua::Stack::push(L, high);
            haylen::lua::Stack::push(L, seconds);
            callMethod(L, 3, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::input
