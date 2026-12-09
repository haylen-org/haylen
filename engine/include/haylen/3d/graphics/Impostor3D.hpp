#pragma once

#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::graphics3d {

// The quad that the impostor surface shader of the engine draws a far model as, such as a tree of a forest: it stands upright from `0` to `1` along `y` and from `-0.5` to `0.5` along `x`, so the matrix of each copy sets its width and height with its axes, and the shader turns it around its vertical axis toward the camera and shows the frame of its atlas that faces the camera most.
class Impostor3D final {
  public:
    [[nodiscard]] static MeshData3D makeQuad();
};

} // namespace haylen::graphics3d
