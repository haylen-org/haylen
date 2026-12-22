#pragma once

#include <optional>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/SearcherClient.hpp"
#include "haylen/lua/SearchersProvider.hpp"

struct lua_State;

namespace haylen::lua {

// The provider of `haylen.lua.Searchers`, which the script plugin gives every plugin, so a plugin of any language finds the Lua modules that no module of the engine, of the package or of `haylen.lua.Modules` takes. Its searcher follows the searchers of the state in `package.searchers` and asks the searchers of plugins in the order they were added, and the first that knows the name gives the source, which compiles as text.
class SearchersService final : public SearchersProvider {
  public:
    // Takes the lifetimes of the kernel, whose owners end the searchers of plugins.
    void start(haylen::core::LifetimesClient lifetimes);

    // Adds the searcher of the service to the end of `package.searchers` of the state.
    void attach(lua_State* L);

    [[nodiscard]] HaylenHandle add(SearcherClient searcher, HaylenOwner owner) override;
    void remove(HaylenHandle searcher) override;

  private:
    static int search(lua_State* L);

    std::optional<haylen::core::ContractRegistry<SearcherClient>> entries;
    std::vector<HaylenHandle> order;
};

} // namespace haylen::lua
