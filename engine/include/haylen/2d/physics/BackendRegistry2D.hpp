#pragma once

#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/core/BackendRegistry.hpp"

namespace haylen::physics2d {

// The backends that can simulate the 2D worlds of the app by name, and the one that new worlds take, which `physics2d.backend` of `haylen.json` names. A world keeps the backend that simulates it alive.
class BackendRegistry2D final : public core::BackendRegistry<Backend2D> {
  public:
    BackendRegistry2D();
};

} // namespace haylen::physics2d
