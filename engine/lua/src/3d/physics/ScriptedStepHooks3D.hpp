#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/physics/World.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::physics3d {

// The step hooks of Lua of a world, which `world:step` runs on the thread of Lua that steps it: the hooks before the step before the world advances, and the hooks after it once the world advanced. A hook ends with its owner, or when it is removed.
struct ScriptedStepHooks3D {
    struct Hook {
        std::uint64_t id = 0;
        haylen::physics3d::World::StepPhase phase = haylen::physics3d::World::StepPhase::Before;
        std::shared_ptr<lua::Owners::Function> function;
    };

    std::uint64_t next = 1;
    std::vector<Hook> hooks;
};

} // namespace haylen::lua::physics3d
