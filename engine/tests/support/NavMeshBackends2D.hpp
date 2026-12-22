#pragma once

#include "haylen/2d/navigation/Backend2D.hpp"

namespace haylen::test {

// The backends of 2D navigation that tests bake with outside an engine.
class NavMeshBackends2D final {
  public:
    // The built-in backend `delaunay`, which lives as long as the process.
    [[nodiscard]] static const navigation2d::Backend2D& getDelaunay();
};

} // namespace haylen::test
