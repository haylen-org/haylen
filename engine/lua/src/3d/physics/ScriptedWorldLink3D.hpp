#pragma once

#include "haylen/core/LifetimeSource.hpp"

namespace haylen::lua::physics3d {

// The tie of a 3D physics world to the Lua state that holds its object, kept in the user value of the object, so the world tells Lua that it ended only while that object and its state live.
struct ScriptedWorldLink3D {
    haylen::core::LifetimeSource lifetime;
};

} // namespace haylen::lua::physics3d
