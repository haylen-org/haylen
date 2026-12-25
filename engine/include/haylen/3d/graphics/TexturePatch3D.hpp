#pragma once

#include <array>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// A run of triangles of a mesh: the sphere around them in the space of the mesh, and the rectangles that they cover in its two sets of texture coordinates, empty at 0 for a set that the mesh lacks. A renderer asks by the patches that a view shows for the parts of a texture, such as with `graphics::Device::requestTiles`.
struct TexturePatch3D {
    math::Sphere3D sphere{};
    std::array<math::Rect2D, 2> coordinates{};
};

} // namespace haylen::graphics3d
