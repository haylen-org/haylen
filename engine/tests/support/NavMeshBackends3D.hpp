#pragma once

#include "haylen/3d/navigation/Backend3D.hpp"

namespace haylen::test {

// The backends of 3D navigation that tests bake with outside an engine.
class NavMeshBackends3D final {
  public:
    // The built-in backend `recast`, which lives as long as the process.
    [[nodiscard]] static const navigation3d::Backend3D& getRecast();
};

} // namespace haylen::test
