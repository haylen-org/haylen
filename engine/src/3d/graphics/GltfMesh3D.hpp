#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"

namespace haylen::graphics3d {

// Reads a mesh of a glTF document into one mesh of a model: every primitive of triangles, strips or fans becomes a submesh of triangles over vertices of one set of attributes, so primitives that lack an attribute that another holds take the value that changes nothing, while primitives of points and lines stay out.
class GltfMesh3D final {
  public:
    struct Result {
        ModelData3D::Mesh mesh;
        std::size_t skippedPrimitives = 0;
    };

    // Reads the joints and weights of the vertices against a skin of `jointCount` joints, or none for 0, when no node bends the mesh with a skin. Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] static Result read(const gltf::Document& document, std::size_t mesh, std::size_t jointCount);

    // Reads the meshes of the levels of detail of `MSFT_lod` on a node into one mesh: the primitives of the first mesh are its submeshes and those of each mesh after it the submeshes of a level of detail with the screen size at its place, a screen size past the meshes adds a level that draws nothing, and each level draws a material with lower levels of `MSFT_lod` with its level of the same place. Throws as `read` does, and for a mesh that draws no triangles.
    [[nodiscard]] static Result readLevels(const gltf::Document& document, std::size_t node, std::span<const std::size_t> meshes, std::span<const float> screenSizes, std::size_t jointCount);

  private:
    static void lowerMaterials(const gltf::Document& document, std::size_t level, ModelData3D::Mesh& mesh, std::vector<MeshData3D::Submesh>& submeshes);
    [[nodiscard]] static std::size_t readParts(const gltf::Document& document, std::size_t mesh, std::size_t jointCount, ModelData3D::Mesh& into, std::vector<MeshData3D>& parts);
    [[nodiscard]] static MeshData3D readPrimitive(const gltf::Document& document, std::size_t mesh, std::size_t primitive, std::size_t jointCount);
    static void readSkin(const gltf::Document& document, std::size_t mesh, std::size_t primitive, std::size_t jointCount, MeshData3D& part);
    static void readTargets(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::span<const std::string> names, MeshData3D& part);
    [[nodiscard]] static std::vector<std::uint32_t> readTriangles(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::size_t vertices);
    [[nodiscard]] static MeshData3D join(std::vector<MeshData3D>& parts, const std::string& owner);
    static void appendTargets(MeshData3D& joined, const MeshData3D& part, const std::vector<bool>& normals, const std::vector<bool>& tangents);
    static void appendOffsets(std::vector<math::Vec3>& values, const std::vector<math::Vec3>& added, std::size_t count);
    [[nodiscard]] static bool anyHas(std::span<const MeshData3D> parts, MeshData3D::Semantic semantic) noexcept;
    [[nodiscard]] static std::vector<std::string> readTargetNames(const gltf::Mesh& mesh);
    [[nodiscard]] static std::vector<math::Vec2> readVec2(const gltf::Document& document, std::size_t accessor);
    [[nodiscard]] static std::vector<math::Vec3> readVec3(const gltf::Document& document, std::size_t accessor);
    [[nodiscard]] static std::vector<math::Vec4> readVec4(const gltf::Document& document, std::size_t accessor);
    [[nodiscard]] static std::vector<math::Color> readColors(const gltf::Document& document, std::size_t accessor);
    [[nodiscard]] static bool drawsTriangles(gltf::Mesh::Primitive::Mode mode) noexcept;
};

} // namespace haylen::graphics3d
