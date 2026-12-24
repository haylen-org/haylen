#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/ModelAccessors3D.hpp"
#include "3d/graphics/ModelPlan3D.hpp"
#include "haylen/3d/gltf/GltfMesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::graphics3d {

// Writes the triangles that a mesh keeps into a mesh of a glTF document: one primitive for each submesh of a level of detail, which holds only the vertices that it draws.
class ModelMeshes3D final {
  public:
    // The submeshes that a level of detail draws within the draw range of the mesh, without the empty ones.
    [[nodiscard]] static std::vector<MeshData3D::Submesh> getSubmeshes(const ModelPlan3D::Mesh& mesh);

    // Fills the mesh of the document of the plan at a place in its list, and tells the plan what the file cannot hold.
    static void write(ModelPlan3D& plan, std::size_t mesh, ModelAccessors3D& accessors);

  private:
    static constexpr std::uint32_t kNoVertex = 0xFFFFFFFFU;

    // The numbers of each vertex that a list takes, and what they are.
    struct Attribute {
        std::string name;
        MeshData3D::Semantic semantic = MeshData3D::Semantic::Position;
        gltf::GltfAccessor3D::Type type = gltf::GltfAccessor3D::Type::Vec3;
        ModelAccessors3D::Use use = ModelAccessors3D::Use::Vertices;
        bool bounds = false;
    };

    ModelMeshes3D(ModelPlan3D& owner, std::size_t mesh, ModelAccessors3D& writer);

    void writeSubmesh(const MeshData3D::Submesh& submesh);
    void collectVertices(const MeshData3D::Submesh& submesh);
    void addAttribute(gltf::GltfMesh3D::Primitive& primitive, const Attribute& attribute);
    void addCoordinates(gltf::GltfMesh3D::Primitive& primitive, std::size_t material);
    void addWeights(gltf::GltfMesh3D::Primitive& primitive);
    void addTargets(gltf::GltfMesh3D::Primitive& primitive);
    void addTargetNames();

    // The values of a vertex as glTF takes them: unit normals and tangents, the side of a tangent as 1 or -1 and colors from 0 to 1.
    [[nodiscard]] std::array<float, 4> getValue(MeshData3D::Semantic semantic, std::uint32_t vertex);
    static void normalize(std::array<float, 4>& value, std::array<float, 3> fallback) noexcept;

    // The four influences of each vertex that a set of joints or weights holds.
    template <typename T> [[nodiscard]] static std::vector<T> getSet(std::span<const T> values, std::size_t influences, std::size_t set) {
        std::vector<T> held;
        held.reserve(values.size() / influences * 4);
        for (std::size_t first = set * 4; first < values.size(); first += influences) {
            const std::span<const T> four = values.subspan(first, 4);
            held.insert(held.end(), four.begin(), four.end());
        }

        return held;
    }

    // The differences of a morph target at the vertices of the primitive, or zeros for a target that moves none of them.
    [[nodiscard]] std::vector<float> getDifferences(std::span<const math::Vec3> differences) const;

    ModelPlan3D& plan;
    const ModelPlan3D::Mesh& source;
    const MeshData3D& data;
    gltf::GltfMesh3D& target;
    ModelAccessors3D& accessors;

    // The vertices of the mesh that the primitive draws, its triangles over them, and the place of each vertex of the mesh among them.
    std::vector<std::uint32_t> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<std::uint32_t> places;
};

} // namespace haylen::graphics3d
