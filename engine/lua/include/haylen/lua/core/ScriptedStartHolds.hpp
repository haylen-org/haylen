// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `cd33e7f214a03db14750659402ac2c67337fb0ccb9b64445e6c9f431ce49f1e1`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/core/StartHoldsClient.hpp"
#include "haylen/core/StartHoldsProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.StartHolds` that a Lua table gives, calling the method of the table with the name of each function. The holds of the start of the app: while a hold lasts, the engine and its plugins run frames and the app waits, such as while the content that it needs downloads or a plugin signs in, and the app starts in the first frame after the last hold ends.
class ScriptedStartHolds final : public haylen::core::StartHoldsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStartHolds() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.StartHolds";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void hold(const haylen::core::StartHoldsClient::Options& options) override {
        // clang-format off
        runMethod("hold", [&](lua_State* L) {
            pushCoreStartHoldsOptions(L, options);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushCoreStartHoldsOptions(lua_State* L, const haylen::core::StartHoldsClient::Options& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::ContractValues::pushOwner(L, value.owner);
        lua_setfield(L, -2, "owner");
        haylen::lua::Stack::push(L, value.seconds);
        lua_setfield(L, -2, "seconds");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
    }
};

} // namespace haylen::lua::core
