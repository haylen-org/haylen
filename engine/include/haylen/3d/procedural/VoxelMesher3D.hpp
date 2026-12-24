#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/3d/procedural/VoxelVolume3D.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::procedural3d {

// Builds the mesh of a chunk or a box of blocks: only the faces that a player can see, joined into as few rectangles as their looks allow, with corners that darken where blocks meet. Chunks side by side meet without a hidden face between them. The texture coordinates count voxels, so a texture that repeats covers one voxel with each copy, upright on the sides.
class VoxelMesher3D final {
  public:
    // How a block looks: the numbers of the materials of its top, its sides and its bottom, which are the materials of the groups of the mesh, its linear color, and whether other blocks show through it. A see-through block, such as water or glass, hides only the faces between two voxels of itself.
    struct Kind {
        std::uint32_t top = 0;
        std::uint32_t side = 0;
        std::uint32_t bottom = 0;
        math::Color color = math::Color::white();
        bool isTransparent = false;
    };

    // The kinds of the blocks, the first for block 1. The occlusion is the share of light that the darkest corner loses, none at 0, and `isMerged` joins equal faces, while a mesh without it has one square for each face.
    struct Options {
        std::span<const Kind> kinds{};
        float occlusion = 0.5F;
        bool isMerged = true;
    };

    VoxelMesher3D() = delete;

    // Returns the mesh with one group for each material, by their numbers, at the place of the section in the world, and with vertex colors where the kinds or the occlusion color it. Throws `std::invalid_argument` for a block without a kind or an occlusion outside 0 to 1.
    [[nodiscard]] static Geometry3D build(const VoxelVolume3D::Section& section, const Options& options);

  private:
    class Builder;
};

} // namespace haylen::procedural3d
