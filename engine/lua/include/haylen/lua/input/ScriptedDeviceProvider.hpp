// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cec3cbacf577e3eff2e099bcfd58f5e9a457800834be40b9d7d20b6597624d42`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/DeviceProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/Rumble.hpp"

namespace haylen::lua::input {

// The provider of the interface `haylen.input.Device` that a Lua table gives, calling the method of the table with the name of each function. A device that a plugin adds, which receives what the app sends it.
class ScriptedDeviceProvider final : public haylen::input::DeviceProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedDeviceProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.input.Device";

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
