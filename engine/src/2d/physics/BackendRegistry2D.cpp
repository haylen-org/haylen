#include "haylen/2d/physics/BackendRegistry2D.hpp"

namespace haylen::physics2d {

BackendRegistry2D::BackendRegistry2D() : core::BackendRegistry<Backend2D>({.kind = "2D physics", .takers = "new worlds", .missing = "No 2D physics backend runs, so no 2D world can start. Take \"haylen.physics2d.box2d\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own."}) {}

} // namespace haylen::physics2d
