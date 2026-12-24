#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gltf {

// An image-based light of the extension `EXT_lights_image_based`, which a scene takes as the light around everything: the rotation of the light, a scale of its brightness, the nine spherical harmonics of the irradiance it gives diffuse surfaces up to the second band, each a linear color, and the faces of its cube of specular radiance prefiltered by roughness, from the sharp level of `specularImageSize` pixels on a side down to the roughest, the images of six faces for each level in the order +X, -X, +Y, -Y, +Z and -Z. A JPEG face holds colors of low dynamic range, and a PNG face with alpha holds light of high dynamic range as RGBD, its color divided by its alpha.
struct GltfImageLight3D {
    std::string name;
    math::Quat rotation;
    float intensity = 1.0F;
    std::array<math::Vec3, 9> irradianceCoefficients{};
    int specularImageSize = 0;
    std::vector<std::array<std::size_t, 6>> specularImages;
    core::Json extras;
    core::Json extensions;
};

} // namespace haylen::gltf
