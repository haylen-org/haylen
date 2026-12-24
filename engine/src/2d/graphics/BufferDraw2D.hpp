#pragma once

#include <cstddef>

#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics2d {

// The buffers of a draw that the GPU writes, which the frame keeps until it is submitted: the instances of sprites or lights or the vertices of a mesh, the indices of a mesh, and the draw record at the offset of its arguments.
struct BufferDraw2D {
    graphics::Buffer vertices;
    graphics::Buffer indices;
    graphics::Buffer arguments;
    std::size_t offset = 0;
};

} // namespace haylen::graphics2d
