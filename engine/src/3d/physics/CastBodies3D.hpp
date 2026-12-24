#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The bodies of a cast that its world repeats after every step: the body it moves with and the bodies it ignores, which it skips together.
class CastBodies3D final {
  public:
    // Throws `std::invalid_argument` with a sentence that names the cast, such as "ray cast", for a body that is not a live body of the world.
    static void check(const PhysicsWorld3D& world, std::string_view cast, const std::optional<Body3D>& body, std::span<const Body3D> ignore);

    // Fills `skipped` with the bodies to ignore and the body the cast moves with.
    static void collect(const std::optional<Body3D>& body, std::span<const Body3D> ignore, std::vector<Body3D>& skipped);

    // Takes the bodies to ignore that the world destroyed since out of both lists, since they hide nothing.
    static void dropGone(std::vector<Body3D>& ignore, std::vector<Body3D>& skipped);
};

} // namespace haylen::physics3d
