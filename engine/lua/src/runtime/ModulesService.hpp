#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModulesProvider.hpp"
#include "haylen/lua/Reference.hpp"

struct lua_State;

namespace haylen::lua {

// The provider of `haylen.lua.Modules`, which the script plugin gives every plugin, so a plugin of any language adds a Lua module by name: a module of Lua source compiles once it is in the Lua state and runs the first time a script requires it, and a module of objects becomes a table of the objects of registered types the first time a script requires it. A module that leaves takes its name out of the state, so a later `require` of it fails, and a module that replaced a module of the engine gives the name back to the module of the engine.
class ModulesService final : public ModulesProvider {
  public:
    // Takes the lifetimes of the kernel, whose owners end the modules of plugins.
    void start(haylen::core::LifetimesClient lifetimes);

    // Gives the Lua state every module added so far and every module added later, until `detach`.
    void attach(lua_State* L);
    void detach() noexcept;

    [[nodiscard]] HaylenHandle add(std::string_view name, ModuleClient module, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle replace(std::string_view name, ModuleClient module, HaylenOwner owner) override;
    void remove(HaylenHandle module) override;

  private:
    // A module under its name, with the loader of the module of the engine that it replaced while it is in the state.
    struct Placed {
        HaylenHandle handle = 0;
        bool replacement = false;
        bool inState = false;
        Reference replaced;
    };

    [[nodiscard]] HaylenHandle enter(std::string_view name, ModuleClient module, HaylenOwner owner, bool replacement);
    void checkName(std::string_view name) const;
    void checkReplaced(std::string_view name) const;
    [[nodiscard]] bool isInState(std::string_view name, const char* table) const;
    void place(const std::string& name, Placed& placed, const ModuleClient& module);
    void forget(HaylenHandle handle);
    static int buildObjects(lua_State* L);

    std::optional<haylen::core::ContractRegistry<ModuleClient>> entries;
    lua_State* state = nullptr;
    std::map<std::string, Placed, std::less<>> names;
};

} // namespace haylen::lua
