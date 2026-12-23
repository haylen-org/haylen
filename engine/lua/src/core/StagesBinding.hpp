#pragma once

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// Installs `haylen.stages`, which adds Lua functions to the stages of the frame among the hooks of the plugins of the engine.
class StagesBinding final {
  public:
    // The plugin that a hook belongs to, which the `before` and `after` of other hooks name, and its own `before` and `after`.
    struct Order {
        std::string_view plugin;
        const std::vector<std::string>& before;
        const std::vector<std::string>& after;
    };

    static void install(lua_State* L);

    // Adds the function to the stage through `haylen.core.StageHooks` and returns the connection that removes it. Throws `haylen::core::ContractError` for a stage that the frame does not have and an order that contradicts the other hooks of the stage.
    [[nodiscard]] static haylen::core::Connection addHook(lua_State* L, std::string_view stage, const Order& order, std::shared_ptr<Owners::Function> function);

  private:
    static constexpr auto kAddFields = std::to_array<std::string_view>({"before", "after", "owner"});

    // The plugin that the hooks of scripts belong to, which the `before` and `after` of other hooks name.
    static constexpr std::string_view kPlugin = "haylen.lua";

    static int add(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::core
