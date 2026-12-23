#pragma once

#include <array>

namespace haylen::graphics3d {

// The record of an instance in the vertex stream of the instances of its world, or of a copy in the stream of its batch: the three rows of its world matrix, its tint in linear light, the three rows of its world matrix in the frame before, its custom data, the texel of the directory of its palette and morph weights in the deformation image of its world, which the copies of a batch share with their instance, the first texel of its attributes in the image of the attributes of its world with their count, and its identity, which the G-buffer keeps.
struct InstanceRecord3D {
    std::array<float, 4> row0{};
    std::array<float, 4> row1{};
    std::array<float, 4> row2{};
    std::array<float, 4> tint{};
    std::array<float, 4> previous0{};
    std::array<float, 4> previous1{};
    std::array<float, 4> previous2{};
    std::array<float, 4> customData{};
    float deform = 0.0F;
    float firstAttribute = 0.0F;
    float attributeCount = 0.0F;
    float identity = 1.0F;

    [[nodiscard]] bool operator==(const InstanceRecord3D&) const noexcept = default;
};

} // namespace haylen::graphics3d
