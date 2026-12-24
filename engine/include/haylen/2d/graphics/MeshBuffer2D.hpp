#pragma once

#include <array>
#include <cstddef>

#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/graphics/Buffer.hpp"

namespace haylen::graphics2d {

// A mesh that the GPU writes, such as by a compute program, which `Renderer2D::drawMeshBuffer` draws while the CPU never learns how many triangles it holds. The vertices lie in `vertices`, a buffer of the usage `vertex`, each `kVertexSize` bytes as `pack` writes it, the 32-bit indices of its triangles in `indices`, a buffer of the usage `index`, and `arguments`, a buffer of the usage `indirect`, holds at `offset` the draw record of `gpu::Device::kIndexedDrawArgumentsSize` bytes whose five counts are the count of indices, 1 instance, the first index, a base added to each index and 0. Its edges draw as the triangles give them, without the fade of `drawMesh`, and a canvas that sorts by y sorts the whole draw by `standingY`.
struct MeshBuffer2D {
    static constexpr std::size_t kVertexSize = 20;

    graphics::Buffer vertices{};
    graphics::Buffer indices{};
    graphics::Buffer arguments{};
    std::size_t offset = 0;
    float standingY = 0.0F;

    // Returns the vertex as the mesh program reads it: the position, the texture coordinates and the color as four bytes of red, green, blue and alpha from the lowest byte.
    [[nodiscard]] static std::array<std::byte, kVertexSize> pack(const MeshVertex2D& vertex) noexcept;
};

} // namespace haylen::graphics2d
