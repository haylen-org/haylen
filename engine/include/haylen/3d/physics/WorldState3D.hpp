#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The state of a 3D physics world at one moment, as `PhysicsWorld3D::save` writes it, which an app keeps in memory to step back for network rollback, to replay a run or to start tests from. It is a snapshot for rollback, exact to the bit, whose contents stay private to the worlds of the process, so it is never written to a file or sent: peers send their inputs and compare the state hashes of their worlds instead. Only a world that holds the same bodies, soft bodies, joints, vehicles, characters, articulations and force fields, made in the same order, takes it back.
class WorldState3D final {
  public:
    // Whether a world saved into the state.
    [[nodiscard]] bool isSaved() const noexcept {
        return !bytes.empty();
    }

  private:
    friend class PhysicsWorld3D;

    std::vector<std::byte> bytes;
    std::uint64_t layout = 0;
    math::DVec3 origin;
    std::vector<math::Vec3> velocities;
    std::vector<float> articulations;
    std::vector<float> vehicles;
    std::vector<double> times;
};

} // namespace haylen::physics3d
