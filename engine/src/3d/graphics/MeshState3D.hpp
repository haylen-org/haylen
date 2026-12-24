#pragma once

#include <cstdint>

#include "3d/graphics/RenderState3D.hpp"

namespace haylen::graphics3d {

// How a draw of the mesh program meets its pass: the faces it draws, whether it writes depth, how it tests depth, how it draws its alpha, the render state of its material, and whether it draws through the projection without the jitter of the antialiasing, as the surfaces without tone mapping do.
struct MeshState3D {
    // The faces that a draw of the mesh program draws, how it tests depth, as the nearest surface so far, as the depth that the surface wrote before or over everything, and how it draws the alpha of its surface, which the third number of the settings of its material block holds: as 1 for a surface that hides what lies behind it, premultiplied over what lies behind it, as the share of the samples of the pixel that it covers, against the noise of hashed alpha, and premultiplied and weighed by its distance into the images of weighted transparency.
    enum class Faces : std::uint8_t {
        Both,
        Front,
        Back,
    };

    enum class DepthTest : std::uint8_t {
        Nearer,
        Equal,
        Always,
        Exact,
    };

    enum class AlphaDraw : std::uint8_t {
        Solid,
        Blend,
        Coverage,
        Hashed,
        Weighted,
    };

    Faces faces = Faces::Front;
    bool writesDepth = true;
    DepthTest depthTest = DepthTest::Nearer;
    AlphaDraw alpha = AlphaDraw::Solid;
    bool adds = false;
    RenderState3D render{};
    bool steady = false;
};

} // namespace haylen::graphics3d
