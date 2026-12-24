#pragma once

#include <string_view>

#include "haylen/3d/gltf/DracoEncoder3D.hpp"
#include "haylen/3d/gltf/GltfAccessor3D.hpp"

namespace draco {
class EncoderBuffer;
class Mesh;
class MeshEncoder;
class PointAttribute;
} // namespace draco

namespace haylen::gltf {

// Compresses triangles with the encoder of Draco. Floats keep the bits that the tools of glTF keep by default, over the range of their attribute, and integers keep every bit.
class DracoMeshEncoder3D final : public DracoEncoder3D {
  public:
    [[nodiscard]] Encoded encode(const GltfDocument3D& document, const GltfMesh3D::Primitive& primitive) const override;

  private:
    static constexpr int kPositionBits = 14;
    static constexpr int kNormalBits = 10;
    static constexpr int kFloatBits = 12;

    // The balance of Draco between the size of the data and the time it takes, from 0 for the smallest data to 10.
    static constexpr int kSpeed = 3;

    static void addAttribute(draco::Mesh& mesh, const GltfDocument3D& document, const GltfMesh3D::Attribute& attribute);
    static void addTriangles(draco::Mesh& mesh, const GltfDocument3D& document, std::size_t indices);
    template <typename T> static void setValues(draco::PointAttribute& target, const GltfDocument3D& document, std::size_t accessor);
    [[nodiscard]] static bool compress(draco::MeshEncoder& encoder, const draco::Mesh& mesh, const GltfMesh3D::Primitive& primitive, draco::EncoderBuffer& buffer);
    [[nodiscard]] static int getBits(std::string_view attribute) noexcept;
};

} // namespace haylen::gltf
