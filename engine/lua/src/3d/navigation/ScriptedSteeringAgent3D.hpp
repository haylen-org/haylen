#pragma once

#include "haylen/3d/navigation/SteeringAgent3D.hpp"
#include "haylen/3d/navigation/Wanderer3D.hpp"

namespace haylen::lua::navigation3d {

// A steering agent created from Lua. It carries its own wandering state, so `agent:wander(dt)` needs nothing else.
struct ScriptedSteeringAgent3D {
    haylen::navigation3d::SteeringAgent3D agent;
    haylen::navigation3d::Wanderer3D wanderer;
};

} // namespace haylen::lua::navigation3d
