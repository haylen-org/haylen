#pragma once

#include <string>

#include "haylen/core/Json.hpp"

namespace haylen::animation {

// A named moment of a clip, in 2D and in 3D alike, such as a footstep, which players report as they pass it with the data that the app or the file gave it.
struct Event {
    float time = 0.0F;
    std::string name{};
    core::Json data{};
};

} // namespace haylen::animation
