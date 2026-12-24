#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// Finishes the texels of a lightmap that a bake wrote into the charts of `MeshTools3D::unwrap`, as `MeshTools3D::dilateLightmap` and `stitchLightmap` describe.
class LightmapSeams3D final {
  public:
    // Fills the texels within the distance of the charts whose middle no triangle covers, ring by ring, each with the mean of its neighbors that hold a value.
    static void dilate(const MeshData3D& mesh, std::span<const std::uint32_t> corners, const MeshTools3D::Lightmap& lightmap, int distance);

    // An edge of the surface that two charts hold, by the texture coordinates of its two ends in each.
    struct Seam {
        std::array<math::Vec2, 2> first{};
        std::array<math::Vec2, 2> second{};
    };

    // Moves the texels around the seams as little as it takes for both sides of each seam to sample the same light.
    static void stitch(std::span<const Seam> seams, const MeshTools3D::Lightmap& lightmap, int iterations);

    LightmapSeams3D() = delete;

  private:
    // The four texels around a place of the lightmap with the share of each that a bilinear sampler takes.
    struct Footprint {
        std::array<std::uint32_t, 4> texels{};
        std::array<float, 4> shares{};
    };

    // A point of a seam, whose samples on both sides must agree.
    struct Pair {
        Footprint first;
        Footprint second;
        float weight = 0.0F;
    };

    [[nodiscard]] static std::vector<std::uint8_t> cover(const MeshData3D& mesh, std::span<const std::uint32_t> corners, const MeshTools3D::Lightmap& lightmap);
    [[nodiscard]] static std::vector<std::uint32_t> findRing(const std::vector<std::uint8_t>& filled, std::span<const std::uint32_t> from, int width, int height);
    static void fillTexel(std::uint32_t texel, const std::vector<std::uint8_t>& filled, const MeshTools3D::Lightmap& lightmap, std::span<float> value);
    [[nodiscard]] static math::Vec2 clamp(math::Vec2 coordinates) noexcept;
    [[nodiscard]] static Footprint sample(math::Vec2 coordinates, const MeshTools3D::Lightmap& lightmap) noexcept;
    static void pull(const Pair& pair, std::span<float> texels) noexcept;
};

} // namespace haylen::graphics3d
