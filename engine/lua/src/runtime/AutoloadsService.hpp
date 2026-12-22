#pragma once

#include <optional>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/lua/AutoloadClient.hpp"
#include "haylen/lua/AutoloadsProvider.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

class Autoloads;

// The provider of `haylen.lua.Autoloads`, which the script plugin gives every plugin, so a plugin of any language adds an autoload of a Lua module to the app. The autoloads added before the app starts load before the autoloads of `lua.autoloads` of `haylen.json`, the ones added while it runs load at once, and an autoload whose owner ends stops.
class AutoloadsService final : public AutoloadsProvider {
  public:
    explicit AutoloadsService(Autoloads& target);

    // Takes the lifetimes of the kernel, whose owners end the autoloads of plugins.
    void start(haylen::core::LifetimesClient lifetimes, haylen::core::Engine& engine);

    // Loads the autoloads added so far as the app starts, and every later one at once, until `end`.
    void begin(lua_State* L);
    void end() noexcept;

    [[nodiscard]] HaylenHandle add(AutoloadClient autoload, HaylenOwner owner) override;
    void remove(HaylenHandle autoload) override;

  private:
    // An autoload of a plugin with whether it loaded, so one that failed to load never stops an autoload of the app of the same name.
    struct Entry {
        HaylenHandle handle = 0;
        std::string name;
        std::string module;
        bool loaded = false;
    };

    void load(HaylenHandle handle);
    void forget(HaylenHandle handle);

    Autoloads& autoloads;
    haylen::core::Engine* engine = nullptr;
    lua_State* state = nullptr;
    std::optional<haylen::core::ContractRegistry<AutoloadClient>> registry;
    std::vector<Entry> entries;
};

} // namespace haylen::lua
