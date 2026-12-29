#pragma once

#include <cstddef>

#include "2d/graphics/GraphImage2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The image that a group, or the shape or the content of a mask, of the frame draws into. Its boxes lie in the pixels of the pass that the canvas around it opened with.
struct GroupImage2D {
    // The pixel size of that pass.
    math::Vec2 pass{};

    // Whether the image holds the whole pass because pixels outside the draws of the group count too, as for a blend that replaces what lies below, draws that read what lies behind them and materials, whose shaders may read the pixel that they draw.
    bool whole = false;

    // The sizes that the blurs of the filter of the group take, which is 0 for a group without one, and how far they and a drop shadow reach past what the group draws.
    std::size_t blurLevels = 0;
    float reach = 0.0F;

    // The box that the draws of the group may change, and the part of it that its composite shows, which nothing shows while it is empty.
    math::Rect2D drawn{};
    math::Rect2D shown{};

    // The groups that must render before this one: 0 for a group that draws no other.
    std::size_t level = 0;

    // The part of the pass that the image holds, the whole pass until the frame places it, the size of an image that holds this group alone, where the part lies in the image, and the page of the atlas that holds it.
    math::Rect2D part{};
    math::Vec2 size{};
    math::Vec2 place{};
    std::size_t page = 0;

    // The image, the blur of the filter of the group and the blur of its drop shadow, which live in the render graph of the frame.
    GraphImage2D image{};
    GraphImage2D blur{};
    GraphImage2D shadow{};
};

} // namespace haylen::graphics2d
