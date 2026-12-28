#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::graphics3d {

// Reads the vertices of the primitives of a glTF document, each with only the vertices that its triangles draw, since the tools that write glTF let the primitives of a mesh share one set of vertices and give each only its indices. An accessor that several primitives share decodes once and leaves with the last of them.
class GltfVertices3D final {
  public:
    // Reads the primitives of triangles of these meshes, a mesh once for each time that it is named, and keeps the document, which outlives it.
    GltfVertices3D(const gltf::GltfDocument3D& source, std::span<const std::size_t> meshes);

    // The joints and weights of vertices one after another, `kWideInfluences` for each vertex.
    struct Influences {
        std::vector<std::uint16_t> joints{};
        std::vector<float> weights{};
    };

    static constexpr std::size_t kNarrowInfluences = 4;
    static constexpr std::size_t kWideInfluences = 8;

    // Reads a primitive with these sets of texture coordinates of the file, against a skin of `jointCount` joints or none for 0, and adds all the influences of its vertices to `influences` unless it is null. The vertices follow the order in which the triangles first name them, while a primitive that draws every vertex keeps them as they are. A primitive without normals is flat shaded, as glTF asks of a reader. Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] MeshData3D read(std::size_t mesh, std::size_t primitive, std::array<std::uint32_t, 2> coordinateSets, std::size_t jointCount, Influences* influences);

    // Returns the corners of a primitive among the vertices that `read` gives another one with the same attributes and targets, so a level of detail takes the vertices of the mesh, or nothing when it names a vertex that the other one leaves out.
    [[nodiscard]] std::optional<std::vector<std::uint32_t>> share(std::size_t mesh, std::size_t primitive, std::size_t otherMesh, std::size_t otherPrimitive);

  private:
    // The influences of the vertices of the primitive read last, for the primitives after it with the same joints and weights.
    struct HeldSkin {
        std::vector<std::size_t> key;
        animation3d::SkinWeights3D skin;
    };

    // The place of a vertex that no triangle named yet.
    static constexpr std::uint32_t kUnplaced = 0xFFFFFFFF;

    [[nodiscard]] static std::vector<std::uint32_t> readTriangles(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::size_t vertices);
    [[nodiscard]] static std::vector<std::string> readTargetNames(const gltf::GltfMesh3D& mesh);

    void release(const gltf::GltfMesh3D::Primitive& primitive);

    // Whether every attribute and target of a primitive holds a value for each of the vertices, which a document that code changed may break.
    [[nodiscard]] bool hasOneCount(const gltf::GltfMesh3D::Primitive& primitive, std::size_t vertices) const;

    // Returns the vertices that the triangles name, in the order of their first use, and gives the corners their places among them, or nothing when the triangles name every one of the vertices, which then stay as they are.
    [[nodiscard]] std::vector<std::uint32_t> selectVertices(std::vector<std::uint32_t>& corners, std::size_t vertices);

    // The values of an accessor for the chosen vertices, or for all of them when none are chosen, each made from the numbers of its element.
    template <typename Value, typename Make> [[nodiscard]] std::vector<Value> readValues(std::size_t accessor, std::span<const std::uint32_t> chosen, Make make);
    [[nodiscard]] std::vector<math::Vec2> readVec2(std::size_t accessor, std::span<const std::uint32_t> chosen);
    [[nodiscard]] std::vector<math::Vec3> readVec3(std::size_t accessor, std::span<const std::uint32_t> chosen);
    [[nodiscard]] std::vector<math::Vec4> readVec4(std::size_t accessor, std::span<const std::uint32_t> chosen);
    [[nodiscard]] std::vector<math::Color> readColors(std::size_t accessor, std::span<const std::uint32_t> chosen);

    [[nodiscard]] const animation3d::SkinWeights3D& getSkin(std::size_t mesh, std::size_t primitive, std::size_t jointCount, std::size_t influences);
    void readSkin(std::size_t mesh, std::size_t primitive, std::size_t jointCount, std::span<const std::uint32_t> chosen, MeshData3D& part);
    void readTargets(const gltf::GltfMesh3D& mesh, const gltf::GltfMesh3D::Primitive& primitive, std::span<const std::uint32_t> chosen, MeshData3D& part);

    // Adds the influences of the vertices in the order that the vertices of the part take, a vertex for each corner of a flat one.
    static void addInfluences(const animation3d::SkinWeights3D& skin, std::span<const std::uint32_t> chosen, std::span<const std::uint32_t> corners, Influences& into);

    // Calls a function with each accessor of the vertices of a primitive.
    template <typename Visit> static void visitAccessors(const gltf::GltfMesh3D::Primitive& primitive, Visit visit);

    const gltf::GltfDocument3D& document;

    // How many more primitives name each accessor, and the numbers of those that a later one reads again.
    std::map<std::size_t, std::size_t> uses;
    std::map<std::size_t, std::vector<float>> values;
    std::array<std::optional<HeldSkin>, 2> skins;
    std::vector<std::uint32_t> places;
};

} // namespace haylen::graphics3d
