#include "haylen/3d/navigation/BackendRegistry3D.hpp"

namespace haylen::navigation3d {

BackendRegistry3D::BackendRegistry3D() : core::BackendRegistry<Backend3D>({.kind = "3D navigation", .takers = "new navigation meshes", .missing = "No 3D navigation backend runs, so no 3D navigation mesh can bake. Take \"haylen.navigation3d.recast\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own."}) {}

} // namespace haylen::navigation3d
