#pragma once

#include <lua.hpp>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "haylen/lua/Stack.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

// The step hooks of Lua of a physics world of either dimension, which the `step` of the world runs on the thread of Lua that steps it: the hooks before the step before the world advances, and the hooks after it once the world advanced. A hook ends with its owner, or when it is removed.
template <typename Phase> class ScriptedStepHooks final {
  public:
    // Finds the hooks of the world at a stack index again, or answers null once the world was destroyed.
    using Find = ScriptedStepHooks* (*)(lua_State* L, int worldIndex);

    std::uint64_t add(Phase phase, std::shared_ptr<Owners::Function> function) {
        const std::uint64_t id = next++;
        hooks.push_back({.id = id, .phase = phase, .function = std::move(function)});
        return id;
    }

    void remove(std::uint64_t id) {
        std::erase_if(hooks, [id](const Hook& each) { return each.id == id; });
    }

    // Runs the hooks of a phase with the time of the step. A hook may add or remove hooks or destroy the world, so the hooks are found again after every call.
    static void run(lua_State* L, int worldIndex, Phase phase, float seconds, Find find) {
        const ScriptedStepHooks* found = find(L, worldIndex);
        if (found == nullptr || found->hooks.empty()) {
            return;
        }

        const std::vector<Hook> running = found->hooks;
        for (const Hook& hook : running) {
            ScriptedStepHooks* current = find(L, worldIndex);
            if (current == nullptr) {
                return;
            }

            const bool held = std::ranges::find(current->hooks, hook.id, &Hook::id) != current->hooks.end();
            if (!held || hook.phase != phase) {
                continue;
            }

            if (!hook.function->push(L)) {
                current->remove(hook.id);
                continue;
            }

            lua::Stack::push(L, seconds);
            lua_call(L, 1, 0);
        }
    }

  private:
    struct Hook {
        std::uint64_t id = 0;
        Phase phase{};
        std::shared_ptr<Owners::Function> function;
    };

    std::uint64_t next = 1;
    std::vector<Hook> hooks;
};

} // namespace haylen::lua
