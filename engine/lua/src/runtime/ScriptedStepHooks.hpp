#pragma once

#include <lua.hpp>

#include <memory>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/lua/Stack.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

// The step hooks of Lua of a physics world of either dimension, which the `step` of the world runs on the thread of Lua that steps it: the hooks before the step before the world advances, and the hooks after it once the world advanced. A hook ends with its connection or its owner.
template <typename Phase> class ScriptedStepHooks final {
  public:
    // Finds the hooks of the world at a stack index, or answers null once the world was destroyed.
    using Find = ScriptedStepHooks* (*)(lua_State* L, int worldIndex);

    // A hook before it may have destroyed the world, which ends the step.
    haylen::core::Connection add(Phase phase, std::shared_ptr<Owners::Function> function, haylen::core::Lifetime owner) {
        // clang-format off
        return getHooks(phase).connect([function = std::move(function)](lua_State* L, int worldIndex, float seconds, Find find) {
            if (find(L, worldIndex) == nullptr || !function->push(L)) {
                return;
            }

            lua::Stack::push(L, seconds);
            lua_call(L, 1, 0);
        }, {.owner = std::move(owner)});
        // clang-format on
    }

    // Runs the hooks of a phase with the time of the step.
    static void run(lua_State* L, int worldIndex, Phase phase, float seconds, Find find) {
        if (ScriptedStepHooks* found = find(L, worldIndex)) {
            found->getHooks(phase).emit(L, worldIndex, seconds, find);
        }
    }

  private:
    using Hooks = haylen::core::Signal<lua_State*, int, float, Find>;

    [[nodiscard]] Hooks& getHooks(Phase phase) noexcept {
        return phase == Phase::Before ? before : after;
    }

    Hooks before;
    Hooks after;
};

} // namespace haylen::lua
