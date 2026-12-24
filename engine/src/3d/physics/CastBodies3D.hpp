#pragma once

#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Body.hpp"

namespace haylen::physics3d {

class World;

// The bodies of a cast that its world repeats after every step: the body it moves with and the bodies it ignores, which it skips together.
class CastBodies3D final {
  public:
    // Throws `std::invalid_argument` with a sentence that names the cast, such as "ray cast", for a body that is not a live body of the world.
    static void check(const World& world, std::string_view cast, const std::optional<Body>& body, std::span<const Body> ignore);

    // Fills `skipped` with the bodies to ignore and the body the cast moves with.
    static void collect(const std::optional<Body>& body, std::span<const Body> ignore, std::vector<Body>& skipped);

    // Takes the bodies to ignore that the world destroyed since out of both lists, since they hide nothing.
    static void dropGone(std::vector<Body>& ignore, std::vector<Body>& skipped);
};

} // namespace haylen::physics3d
