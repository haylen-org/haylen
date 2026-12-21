#pragma once

#include <memory>

#include "haylen/3d/animation/Track3D.hpp"

namespace haylen::lua::animation3d {

// A track that Lua holds: a track of its own, or a track of a clip, which it keeps alive.
struct ScriptedTrack3D {
    std::shared_ptr<const haylen::animation3d::Track3D> track;
};

} // namespace haylen::lua::animation3d
