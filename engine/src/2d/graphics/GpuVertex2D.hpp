#pragma once

#include <array>
#include <cstdint>

namespace haylen::graphics2d {

// One mesh vertex as the mesh shader reads it from the vertex buffer.
struct GpuVertex2D {
    std::array<float, 2> position;
    std::array<float, 2> uv;
    std::uint32_t color;
};

} // namespace haylen::graphics2d
