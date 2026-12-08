#pragma once

#include <array>
#include <vector>

#include "haylen/graphics/RenderTarget.hpp"

namespace haylen::graphics2d {

// The images of one group of a frame: the image it draws into with the pixel size of its pass, and the chains that the blur of its filter and the blur of its drop shadow shrink into, a pair of targets at half the size and a pair at each smaller size the radius reaches, which the group grows the first time it blurs.
struct GroupTargets {
    graphics::RenderTarget image;
    std::vector<std::array<graphics::RenderTarget, 2>> blur;
    std::vector<std::array<graphics::RenderTarget, 2>> shadow;
};

} // namespace haylen::graphics2d
