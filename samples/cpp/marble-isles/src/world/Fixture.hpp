#pragma once

#include "haylen/3d/physics/Body3D.hpp"

namespace marble {

class Marble;

// A part of a course that moves or acts on the marble by itself.
class Fixture {
  public:
    Fixture() = default;
    virtual ~Fixture() = default;

    Fixture(const Fixture&) = delete;
    Fixture& operator=(const Fixture&) = delete;

    // Runs before each step of the physics.
    virtual void step(float seconds) = 0;

    // Shows the fixture as it stands between the last two steps.
    virtual void update(float seconds, float blend) = 0;

    // Hears that the marble met a body, and returns whether the fixture threw it back.
    virtual bool touch(const haylen::physics3d::Body3D& body, Marble& marble);
};

} // namespace marble
