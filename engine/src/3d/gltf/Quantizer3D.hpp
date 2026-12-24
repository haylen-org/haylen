#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace haylen::gltf {

// Keeps the numbers of vertices in fewer bits, as the normalized and the small integers of glTF hold them.
class Quantizer3D final {
  public:
    // The extension that a file needs for normals and tangents in bytes, while glTF itself takes the other numbers in fewer bits.
    static constexpr std::string_view kExtension = "KHR_mesh_quantization";

    Quantizer3D() = delete;

    [[nodiscard]] static bool isUnitRange(std::span<const float> values) noexcept;

    // Numbers from -1 to 1, such as those of normals and tangents, in signed bytes.
    [[nodiscard]] static std::vector<std::int8_t> toSignedBytes(std::span<const float> values);

    // Numbers from 0 to 1, such as those of texture coordinates and colors, in 16 bits.
    [[nodiscard]] static std::vector<std::uint16_t> toShorts(std::span<const float> values);

    // The weights of vertices of a count of influences each, in bytes that still add up to one for each vertex.
    [[nodiscard]] static std::vector<std::uint8_t> toWeightBytes(std::span<const float> weights, std::size_t influences);

    // The joints in bytes, or nothing when one of them needs 16 bits.
    [[nodiscard]] static std::optional<std::vector<std::uint8_t>> toJointBytes(std::span<const std::uint16_t> joints);
};

} // namespace haylen::gltf
