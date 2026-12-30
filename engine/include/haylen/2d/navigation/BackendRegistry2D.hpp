#pragma once

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/core/BackendRegistry.hpp"

namespace haylen::navigation2d {

// The backends that can bake the navigation meshes of 2D of the app by name, and the one that new meshes take, which `navigation2d.backend` of `haylen.json` names. The `.navmesh2d` files of the app decode on workers, which read it meanwhile. The meshes that a backend baked keep working once it left, since each one holds what its backend made for it.
class BackendRegistry2D final : public core::BackendRegistry<Backend2D> {
  public:
    BackendRegistry2D();
};

} // namespace haylen::navigation2d
