#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/math/Vec2.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// A flat surface of the world around the person that a runtime or an extension tracks, such as the floor, a wall or a table: the middle of the plane in the space of the session, whose y axis is its normal, and its outline in the x and z of that pose.
struct Plane {
    using Alignment = TrackingClient::PlaneAlignment;

    std::uint64_t id = 0;
    SessionClient::Pose pose{};
    Alignment alignment = Alignment::Horizontal;
    std::string label;
    std::vector<math::Vec2> polygon;
};

} // namespace haylen::xr
