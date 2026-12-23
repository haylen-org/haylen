#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// How many meters of a mesh one repeat of its texture coordinates covers, for each material slot of its first level and each of its two sets of coordinates, which tells how large a texture shows on the screen.
class RepeatSizes3D final {
  public:
    RepeatSizes3D() = default;
    explicit RepeatSizes3D(const MeshData3D& data);

    // The size that nine tenths of the area of the triangles of a material slot stay within, or infinity where the triangles stretch one point of a texture over themselves, as a mesh colored by a palette does, or the mesh lacks the slot or the set.
    [[nodiscard]] float find(std::uint32_t material, int set) const noexcept;

  private:
    // The sizes run from 2 to the -16 to 2 to the 16 meters in steps of a quarter of a level, and the last bucket holds every larger one.
    static constexpr int kStepsPerLevel = 4;
    static constexpr int kSmallest = -16 * kStepsPerLevel;
    static constexpr std::size_t kBuckets = (32 * kStepsPerLevel) + 1;
    static constexpr double kShare = 0.9;

    struct Slot {
        std::uint32_t material = 0;
        std::array<float, 2> sizes{};
    };

    [[nodiscard]] static float measure(const MeshData3D& data, std::span<const MeshData3D::Submesh> submeshes, std::uint32_t material, std::span<const math::Vec2> coordinates);
    [[nodiscard]] static std::size_t findBucket(double area, double textureArea) noexcept;

    // The slots in the order of their numbers.
    std::vector<Slot> slots;
};

} // namespace haylen::graphics3d
