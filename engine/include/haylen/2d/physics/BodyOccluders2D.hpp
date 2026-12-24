#pragma once

#include <vector>

#include "haylen/2d/lighting/Occluder2D.hpp"

namespace haylen::physics2d {

class Body2D;
class PhysicsWorld2D;

// Turns the shapes of a body into the occluders that block the light of the lights of 2D.
class BodyOccluders2D final {
  public:
    // Builds one occluder per shape of a body, in the space of the body at the position and rotation it has now: polygons, boxes, circles and capsules closed, and segments and chains open. Occluders of moving bodies follow them when they take the position and rotation of the body every frame.
    [[nodiscard]] static std::vector<lighting2d::Occluder2D> build(const PhysicsWorld2D& world, const Body2D& body);

  private:
    static constexpr int kCurveSegments = 16;
};

} // namespace haylen::physics2d
