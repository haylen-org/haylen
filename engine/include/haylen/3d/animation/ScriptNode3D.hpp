#pragma once

#include <functional>
#include <span>
#include <string>
#include <vector>

namespace haylen::animation3d {

// A node of the animation of an animator that blends layers by weights that code writes: once in every frame, before the animators sample their clips, its function writes one weight for each of its inputs, the names of layers of the animator that override the pose, and the inputs blend by their shares of the sum over the pose below them, so weights of 1 and 3 give a quarter and three quarters. Each weight is a finite number of 0 or more, and the weights of a frame must not all be 0. A frame that the function leaves without writing keeps the weights of the frame before, which start as equal shares. The node sets the weights of its layers in every frame, so a fade of one of them lasts until the next frame.
struct ScriptNode3D {
    std::vector<std::string> inputs{};
    std::function<void(float deltaSeconds, std::span<float> weights)> evaluate{};
};

} // namespace haylen::animation3d
