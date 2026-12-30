#pragma once

#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/core/BackendRegistry.hpp"

namespace haylen::navigation3d {

// The backends that can bake the navigation meshes of 3D of the app by name, and the one that new meshes take, which `navigation3d.backend` of `haylen.json` names. The `.navmesh3d` files of the app decode on workers, which read it meanwhile. The meshes that a backend baked keep working once it left, since each one holds what its backend made for it.
class BackendRegistry3D final : public core::BackendRegistry<Backend3D> {
  public:
    BackendRegistry3D();
};

} // namespace haylen::navigation3d
