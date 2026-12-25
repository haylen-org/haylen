#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/TexturePatch3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The patches of the triangles of a mesh, for each material slot of its first level, which tell the parts of its textures that a view shows.
class TexturePatches3D final {
  public:
    TexturePatches3D() = default;
    explicit TexturePatches3D(const MeshData3D& data);

    // The patches of a material slot, none for a slot that the mesh lacks and for a mesh without texture coordinates.
    [[nodiscard]] std::span<const TexturePatch3D> find(std::uint32_t material) const noexcept;

  private:
    // The triangles of a patch, which lie side by side in the order that suits the GPU, and the most patches of a submesh, past which each one holds more triangles.
    static constexpr std::size_t kTriangles = 128;
    static constexpr std::size_t kMostPatches = 2048;

    struct Slot {
        std::uint32_t material = 0;
        std::size_t first = 0;
        std::size_t count = 0;
    };

    [[nodiscard]] static TexturePatch3D measure(const MeshData3D& data, std::size_t first, std::size_t end);
    [[nodiscard]] static math::Rect2D measureCoordinates(const MeshData3D& data, std::span<const math::Vec2> coordinates, std::size_t first, std::size_t end);

    // The slots in the order of their numbers, whose patches follow one another.
    std::vector<Slot> slots;
    std::vector<TexturePatch3D> patches;
};

} // namespace haylen::graphics3d
