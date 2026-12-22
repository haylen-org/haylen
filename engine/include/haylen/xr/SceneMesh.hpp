#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// A mesh of the surfaces of the world around the person that a runtime or an extension tracks, such as a room with its furniture, with its vertices in the space of its pose and three of them for each triangle. Its revision grows whenever the runtime changes it, so whoever draws it or builds a collider of it does that again only for a new revision.
struct SceneMesh {
    std::uint64_t id = 0;
    std::uint64_t revision = 0;
    SessionClient::Pose pose{};
    std::string label;
    std::vector<math::Vec3> vertices;
    std::vector<std::uint32_t> indices;
};

} // namespace haylen::xr
