#pragma once

#include <array>

namespace haylen::graphics3d {

// The four vectors of a light that the mesh program reads, whose direction holds its type in its fourth number plus `kDetailStep` times the place of the record of its details, whose color holds the intensity of its shadows in its fourth number and whose extra holds the first tile of its shadows plus 1 in its third number and in its fourth the channel of the occlusion image of its contact shadows, stencil volumes and planar shadows plus `kSourceStep` times the radius of its source in whole millimeters. The record of the details of a light holds its specular share, the lower and upper 16 bits of its layers and the layer of its cookie in the array of the textures of the decals plus `kCookieLayers` times its fog intensity in steps of 1 over `kFogIntensitySteps`, and then the rows that take a point of the world into the space of its cookie.
struct LightRecord3D {
    std::array<float, 4> position{};
    std::array<float, 4> direction{};
    std::array<float, 4> color{};
    std::array<float, 4> extra{};

    [[nodiscard]] bool operator==(const LightRecord3D&) const noexcept = default;
};

} // namespace haylen::graphics3d
