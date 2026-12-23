#pragma once

#include "haylen/math/DVec3.hpp"

namespace haylen::nodes3d {

// A move of the origin of a tree of 3D nodes, as `NodeTree3D::originShifted` tells it once every node of the tree has its new position. What follows the tree keeps the origin that it stands at and moves by what lies between that and the new one, so hearing a move twice changes nothing.
struct OriginShift3D {
    // The place of the origin in the world now, and how far it moved, by which every position in the space of the tree is smaller.
    math::DVec3 origin{};
    math::DVec3 offset{};

    // Whether the tree went back to a saved state that stood at another origin, whose other saved parts bring their own positions back.
    bool restored = false;
};

} // namespace haylen::nodes3d
