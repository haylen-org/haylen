#pragma once

#include <array>

#include "2d/graphics/GraphImage2D.hpp"

namespace haylen::graphics2d {

// The images of a composited canvas in the render graph of the frame, at the pixel size it covers, where an image that the canvas does not need stays invalid. The scene takes the colors of its draws, and a lit canvas also fills the emission, the surface normals with their specular strength, and the light mask, layer and shininess the light pass reads into the light map. The distortion holds the blurred coverage of the distortion draws, the backdrop a copy of the scene for a group that mixes with what lies below it, the stages of the composite and the post-processing materials take turns between the two post images, and bloom and blur hold the results of their blurs.
struct LitTargets2D {
    GraphImage2D scene;
    GraphImage2D emission;
    GraphImage2D surface;
    GraphImage2D info;
    GraphImage2D light;
    GraphImage2D distortion;
    GraphImage2D backdrop;
    std::array<GraphImage2D, 2> post;
    GraphImage2D bloom;
    GraphImage2D blur;
};

} // namespace haylen::graphics2d
