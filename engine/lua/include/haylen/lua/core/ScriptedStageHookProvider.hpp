// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5fbd32b43fb2963ea3388563373f334213a6b0cb382ecf1ee3bca7c03029a3c6`.
#pragma once

#include <lua.hpp>
#include <string>
#include <string_view>

#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHookProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the interface `haylen.core.StageHook` that a Lua table gives, calling the method of the table with the name of each function. A hook of a stage of the frame that a plugin adds while the app runs.
class ScriptedStageHookProvider final : public haylen::core::StageHookProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStageHookProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.StageHook";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"run"});
    }

    void run(const haylen::core::StageHookClient::Context& context) override {
        // clang-format off
        runMethod("run", [&](lua_State* L) {
            pushCoreStageHookContext(L, context);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushCoreStageHookContext(lua_State* L, const haylen::core::StageHookClient::Context& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::ContractValues::pushName(L, value.stage);
        lua_setfield(L, -2, "stage");
        haylen::lua::Stack::push(L, value.frame);
        lua_setfield(L, -2, "frame");
        haylen::lua::Stack::push(L, value.delta);
        lua_setfield(L, -2, "delta");
        haylen::lua::Stack::push(L, value.step);
        lua_setfield(L, -2, "step");
        haylen::lua::Stack::push(L, value.drawing);
        lua_setfield(L, -2, "drawing");
    }
};

} // namespace haylen::lua::core
