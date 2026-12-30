#pragma once

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/ModuleClient.hpp"
#include "haylen/lua/ModulesProvider.hpp"
#include "haylen/lua/Reference.hpp"

struct lua_State;

namespace haylen::lua {

// The provider of `haylen.lua.Modules`, which the script plugin gives every plugin, so a plugin of any language adds a Lua module by name: a module of Lua source compiles once it is in the Lua state and runs the first time a script requires it, and a module of objects becomes a table of the objects of registered types the first time a script requires it. A module that leaves takes its name out of the state, so a later `require` of it fails, and a module that replaced a module of the engine gives the name back to what it stood in front of. Several plugins replace one module, each in front of the ones before it, and each reaches the module that it stands in front of.
class ModulesService final : public ModulesProvider {
  public:
    // Takes the lifetimes of the kernel, whose owners end the modules of plugins.
    void start(haylen::core::LifetimesClient lifetimes);

    // Gives the Lua state every module added so far and every module added later, until `detach`.
    void attach(lua_State* L);
    void detach() noexcept;

    HaylenHandle add(std::string_view name, ModuleClient module, HaylenOwner owner) override;
    HaylenHandle replace(std::string_view name, ModuleClient module, HaylenOwner owner) override;
    void remove(HaylenHandle module) override;

  private:
    // A module under its name. A replacement keeps its loader and the function that hands it what it stands in front of while it is in the state.
    struct Layer {
        HaylenHandle handle = 0;
        bool replacement = false;
        bool inState = false;
        Reference loader;
        Reference inner;
    };

    [[nodiscard]] HaylenHandle enter(std::string_view name, ModuleClient module, HaylenOwner owner, bool replacement);
    void checkName(std::string_view name) const;
    void checkReplaced(std::string_view name) const;
    [[nodiscard]] bool isInState(std::string_view name, const char* table) const;
    void place(const std::string& name, Layer& layer, const ModuleClient& module);
    void forget(HaylenHandle handle);
    void takeOut(const std::string& name, std::vector<Layer>& layers, std::size_t index);
    static int buildObjects(lua_State* L);

    std::optional<haylen::core::ContractRegistry<ModuleClient>> entries;
    lua_State* state = nullptr;

    // The modules of each name in the order they were added: one module of a plugin, or the replacements of a module of the engine, the last one in front.
    std::map<std::string, std::vector<Layer>, std::less<>> names;
};

} // namespace haylen::lua
