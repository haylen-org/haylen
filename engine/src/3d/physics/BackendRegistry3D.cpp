#include "haylen/3d/physics/BackendRegistry3D.hpp"

namespace haylen::physics3d {

BackendRegistry3D::BackendRegistry3D() : core::BackendRegistry<Backend3D>({.kind = "3D physics", .takers = "new worlds", .missing = "No 3D physics backend runs, so no 3D world can start. Take \"haylen.physics3d.jolt\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own."}) {}

} // namespace haylen::physics3d
