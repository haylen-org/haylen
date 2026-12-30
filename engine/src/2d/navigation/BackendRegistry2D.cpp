#include "haylen/2d/navigation/BackendRegistry2D.hpp"

namespace haylen::navigation2d {

BackendRegistry2D::BackendRegistry2D() : core::BackendRegistry<Backend2D>({.kind = "2D navigation", .takers = "new navigation meshes", .missing = "No 2D navigation backend runs, so no 2D navigation mesh can bake. Take \"haylen.navigation2d.delaunay\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own."}) {}

} // namespace haylen::navigation2d
