#pragma once

#include <array>

#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// The lights block of the mesh program, laid out under the std140 rules: the position of the camera with the exposure of the view, the count of the lights without a position, which come first, and of those with one, the row of the view matrix that gives the depth of a point along the camera and the row that gives its place to the right of the camera, the settings of logarithmic depth, the numbers that give the distance of a fragment from its position with logarithmic depth, the settings of the clusters of the lights, 1 in the first number of the row of the screen when the effects of the view write the ambient occlusion, and the environment of the view: its reflection intensity, the count of the mip levels of its reflection cube less 1 and 1 when it gives ambient light, the inverse of the rotation of its sky as a quaternion, which takes a direction of the world back into its cube, with the nine spherical harmonics of the illuminance of its ambient light turned with its sky. The third number of the counts is 1 for a view of 8 bits, which keeps its light compressed, and the fourth is 1 for a view whose format holds no light below 0, whose surfaces bring their light into the gamut of sRGB before they write it. The fog of the view follows: its own light in linear light with the number of its falloff, 0 for a view without fog, its density, its height from the origin of the world, how fast it thins out above it and where it starts, the most that it hides, its share over the background, 1 over the meters from its start to its end for a linear one and the share of its light that the environment gives, the direction toward the strongest directional light of the view with the anisotropy, and the light of that light that the fog scatters with the share that it scatters of every light. The place of the grid of the fog closes the block: the cells in a pixel, 0 for a view without one, the place of the corner of the image across its columns and down its rows and the meters that it reaches, and its columns, rows and slices with the slices of each doubling of the distance. The air of the view and its volumes of fog close the block: the light of the sun that they glow around with their count, 1 in the first number of the next row for a fog of the view that shows its lights in the grid, and their records.
struct LightsBlock3D {
    // A volume of fog as `haylen_fog3d` of the shader library reads it: the rows that take a point of the world into the volume, whose faces lie at 1 and -1 along each axis, its density, its anisotropy, 1 for an ellipsoid and the cells of its noise in a meter, its own light in linear light with the share of it that the environment gives, how far its fade reaches inward along each axis as a share of half its size with the strength of its noise, the place of its noise, and the share of each color of a light that it scatters.
    struct FogVolumeRecord {
        std::array<std::array<float, 4>, 3> rows{};
        std::array<float, 4> numbers{};
        std::array<float, 4> light{};
        std::array<float, 4> fade{};
        std::array<float, 4> noise{};
        std::array<float, 4> scattering{};

        [[nodiscard]] bool operator==(const FogVolumeRecord&) const noexcept = default;
    };

    std::array<float, 4> eye{};
    std::array<float, 4> counts{};
    std::array<float, 4> depthRow{};
    std::array<float, 4> sideRow{};
    std::array<float, 4> logDepth{};
    std::array<float, 4> fragmentDistance{};
    std::array<float, 4> clusterTiles{};
    std::array<float, 4> clusterSlices{};
    std::array<float, 4> screen{};
    std::array<float, 4> environment{};
    std::array<float, 4> environmentTurn{};
    std::array<std::array<float, 4>, 9> irradiance{};
    std::array<float, 4> fogLight{};
    std::array<float, 4> fogNumbers{};
    std::array<float, 4> fogLimits{};
    std::array<float, 4> fogSun{};
    std::array<float, 4> fogSunLight{};
    std::array<float, 4> start{};
    std::array<float, 4> fogGrid{};
    std::array<float, 4> fogGridSize{};
    std::array<float, 4> airGas{};
    std::array<float, 4> airHaze{};
    std::array<float, 4> airHazeExtinction{};
    std::array<float, 4> airScattered{};
    std::array<std::array<float, 4>, 2> airToward{};
    std::array<std::array<float, 4>, 2> airLight{};
    std::array<float, 4> fogVolumeSun{};
    std::array<float, 4> fogVolumeNumbers{};
    std::array<FogVolumeRecord, RenderWorld3D::kMaxViewFogVolumes> fogVolumes{};

    [[nodiscard]] bool operator==(const LightsBlock3D&) const noexcept = default;
};

} // namespace haylen::graphics3d
