#include "haylen/2d/graphics/MeshBuffer2D.hpp"

#include <bit>

#include "2d/graphics/GpuVertex.hpp"

namespace haylen::graphics2d {

std::array<std::byte, MeshBuffer2D::kVertexSize> MeshBuffer2D::pack(const MeshVertex& vertex) noexcept {
    static_assert(sizeof(GpuVertex) == kVertexSize);
    const GpuVertex packed{{vertex.position.x, vertex.position.y}, {vertex.uv.x, vertex.uv.y}, vertex.color.toRgba8()};
    return std::bit_cast<std::array<std::byte, kVertexSize>>(packed);
}

} // namespace haylen::graphics2d
