// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `dd13d60f9f6f9d6448bba00c6ea298e76f6b966b3965b659c7f0d818ea667698`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHooksClient.hpp"
#include "haylen/core/StageHooksProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The provider of the service `haylen.core.StageHooks` that a Lua table gives, calling the method of the table with the name of each function. The hooks that plugins add to the stages of the frame while the app runs, such as the hooks of scripts, which run among the hooks that the definitions of plugins declare, placed by the same `before` and `after`. A hook runs from the next run of its stage on, and a hook that leaves runs no more, also within the run of its stage.
class ScriptedStageHooksProvider final : public haylen::core::StageHooksProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedStageHooksProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.core.StageHooks";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove"});
    }

    HaylenHandle add(std::string_view stage, const haylen::core::StageHooksClient::Placement& placement, haylen::core::StageHookClient hook, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, stage);
            pushCoreStageHooksPlacement(L, placement);
            haylen::lua::ContractValues::pushObject(L, hook.getObject(), "haylen.core.StageHook", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 4, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle hook) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, hook);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

  private:
    static void pushCoreStageHooksPlacement(lua_State* L, const haylen::core::StageHooksClient::Placement& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.plugin);
        lua_setfield(L, -2, "plugin");
        pushStringList(L, value.before);
        lua_setfield(L, -2, "before");
        pushStringList(L, value.after);
        lua_setfield(L, -2, "after");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }
};

} // namespace haylen::lua::core
