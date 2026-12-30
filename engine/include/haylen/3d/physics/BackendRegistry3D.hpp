#pragma once

#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/core/BackendRegistry.hpp"

namespace haylen::physics3d {

// The backends that can simulate the 3D worlds of the app by name, and the one that new worlds take, which `physics3d.backend` of `haylen.json` names. A world keeps the backend that simulates it alive.
class BackendRegistry3D final : public core::BackendRegistry<Backend3D> {
  public:
    BackendRegistry3D();
};

} // namespace haylen::physics3d
