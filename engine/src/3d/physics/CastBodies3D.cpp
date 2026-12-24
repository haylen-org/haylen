#include "3d/physics/CastBodies3D.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

#include "haylen/3d/physics/World.hpp"

namespace haylen::physics3d {

void CastBodies3D::check(const World& world, std::string_view cast, const std::optional<Body>& body, std::span<const Body> ignore) {
    const auto ours = [&world](const Body& each) { return each.getWorldKey() == world.getKey() && each.isValid(); };
    if (body && !ours(*body)) {
        throw std::invalid_argument(std::format("The body that a {} moves with must be a live body of its world.", cast));
    }

    if (!std::ranges::all_of(ignore, ours)) {
        throw std::invalid_argument(std::format("The bodies that a {} ignores must be live bodies of its world.", cast));
    }
}

void CastBodies3D::collect(const std::optional<Body>& body, std::span<const Body> ignore, std::vector<Body>& skipped) {
    skipped.assign(ignore.begin(), ignore.end());
    if (body) {
        skipped.push_back(*body);
    }
}

void CastBodies3D::dropGone(std::vector<Body>& ignore, std::vector<Body>& skipped) {
    const auto isGone = [](const Body& each) { return !each.isValid(); };
    if (std::erase_if(skipped, isGone) > 0) {
        std::erase_if(ignore, isGone);
    }
}

} // namespace haylen::physics3d
