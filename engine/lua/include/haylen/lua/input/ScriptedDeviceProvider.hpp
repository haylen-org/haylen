// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e50b7caec3b4391dc906dee06a7552e771b48bf47204678bd9c372de5ed51414`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/input/DeviceProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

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
