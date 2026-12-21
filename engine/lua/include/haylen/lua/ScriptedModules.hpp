// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `197d316945532b785251c3a69ae3e996108102e1aca73c9da99a8cdd2dfe6a24`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModulesProvider.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua {

// The provider of the service `haylen.lua.Modules` that a Lua table gives, calling the method of the table with the name of each function. The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own.
class ScriptedModules final : public haylen::lua::ModulesProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedModules() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.lua.Modules";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::lua::ModuleClient module, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, module.getObject(), "haylen.lua.Module", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle module) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, module);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua
