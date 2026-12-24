// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `327fbe600b684ac6eaa71812e82933ab96704b2e84b9a0ec3284a3d2ec4d72d8`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/debug/MonitorProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::debug {

// The provider of the interface `haylen.debug.Monitor` that a Lua table gives, calling the method of the table with the name of each function. A value that the statistics sample once per frame and show with a graph of its recent history, such as the number of enemies or the size of a queue.
class ScriptedMonitorProvider final : public haylen::debug::MonitorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMonitorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.debug.Monitor";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"sample"});
    }

    [[nodiscard]] double sample() override {
        double result{};
        // clang-format off
        runMethod("sample", [&](lua_State* L) {
            callMethod(L, 0, 1);
            result = haylen::lua::Stack::read<double>(L, -1);
        });
        // clang-format on
        return result;
    }
};

} // namespace haylen::lua::debug
