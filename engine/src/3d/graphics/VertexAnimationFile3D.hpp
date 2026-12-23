#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/VertexAnimationData3D.hpp"

namespace haylen::content {
class BinaryReader;
class BinaryWriter;
} // namespace haylen::content

namespace haylen::graphics3d {

// The `.vertexanimation` format: the parts of a mesh that its frames do not hold, the materials of its slots, its clips, the box around every frame and the texels of the frames, in little-endian order after the magic `HVAN` and the version. Its bytes may be hostile, so the reader checks every count against the bytes that remain before it makes room for it, and every value before it uses it.
class VertexAnimationFile3D final {
  public:
    static constexpr std::uint32_t kMagic = 0x4E415648;
    static constexpr std::uint32_t kVersion = 1;
    static constexpr std::size_t kMaxName = 256;

    // The number of a slot without a material.
    static constexpr std::uint32_t kNoMaterial = 0xFFFFFFFF;

    [[nodiscard]] static std::vector<std::uint8_t> encode(const VertexAnimationData3D& animation);

    // Throws `std::runtime_error` that names the file for bytes that break any rule of the format.
    [[nodiscard]] static VertexAnimationData3D decode(std::span<const std::uint8_t> bytes, std::string_view file);

  private:
    // The attributes of the mesh, a bit for each one that it has.
    static constexpr std::uint8_t kNormals = 1;
    static constexpr std::uint8_t kTangents = 2;
    static constexpr std::uint8_t kUv0 = 4;
    static constexpr std::uint8_t kUv1 = 8;
    static constexpr std::uint8_t kColors = 16;

    static void writeFloat(content::BinaryWriter& writer, float value);
    static void writeCount(content::BinaryWriter& writer, std::size_t value);
    static void writeSubmeshes(content::BinaryWriter& writer, std::span<const MeshData3D::Submesh> submeshes);
    static void writeMesh(content::BinaryWriter& writer, const MeshData3D& mesh);

    [[nodiscard]] static float readFinite(content::BinaryReader& reader);
    [[nodiscard]] static bool readFlag(content::BinaryReader& reader);
    [[nodiscard]] static std::size_t readCount(content::BinaryReader& reader, std::size_t itemSize);
    [[nodiscard]] static std::vector<MeshData3D::Submesh> readSubmeshes(content::BinaryReader& reader);

    // Reads the mesh with its positions, normals and tangents at zero, which the first frame gives it once the texels are read.
    [[nodiscard]] static MeshData3D readMesh(content::BinaryReader& reader);
    static void readClips(content::BinaryReader& reader, VertexAnimationData3D& animation);
    static void readBox(content::BinaryReader& reader, VertexAnimationData3D& animation);
    static void readTexels(content::BinaryReader& reader, VertexAnimationData3D& animation);
};

} // namespace haylen::graphics3d
