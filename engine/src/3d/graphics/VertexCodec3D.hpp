#pragma once

#include <array>
#include <cstddef>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Writes and reads one value of an attribute of a mesh in the formats of `MeshData3D::Format`, as the GPU reads the same bytes. A value travels as four numbers, of which an attribute takes as many as it has.
class VertexCodec3D final {
  public:
    using Value = std::array<float, 4>;

    // The least and the most that a number of the attribute takes in the format, which only the texture coordinates, colors, joints and positions can pass.
    struct Range {
        float least = 0.0F;
        float most = 0.0F;
    };

    VertexCodec3D() = delete;

    [[nodiscard]] static Range getRange(MeshData3D::Semantic semantic, MeshData3D::Format format) noexcept;

    static void write(MeshData3D::Semantic semantic, MeshData3D::Format format, const Value& value, std::byte* target);
    [[nodiscard]] static Value read(MeshData3D::Semantic semantic, MeshData3D::Format format, const std::byte* source);

  private:
    static constexpr float kByteSteps = 255.0F;
    static constexpr float kSignedByteSteps = 127.0F;
    static constexpr float kShortSteps = 65535.0F;
    static constexpr float kSignedShortSteps = 32767.0F;
    static constexpr float kPackedSteps = 1023.0F;

    // Whether the attribute is a direction, whose numbers go from -1 to 1.
    [[nodiscard]] static bool isDirection(MeshData3D::Semantic semantic) noexcept;

    // Scales the weights of a skin so they add up to one, and rounds them to steps whose sum stays one, with the largest weight taking what the rounding of the others leaves.
    [[nodiscard]] static Value roundWeights(const Value& weights, float steps) noexcept;

    [[nodiscard]] static math::Vec2 foldNormal(math::Vec3 normal) noexcept;
    [[nodiscard]] static math::Vec3 unfoldNormal(math::Vec2 folded) noexcept;

    template <typename Number> static void writeSteps(const Value& value, std::size_t count, float steps, std::byte* target);
    template <typename Number> [[nodiscard]] static Value readSteps(std::size_t count, float steps, const std::byte* source);
    static void writePacked(const Value& value, std::byte* target);
    [[nodiscard]] static Value readPacked(const std::byte* source);
};

} // namespace haylen::graphics3d
