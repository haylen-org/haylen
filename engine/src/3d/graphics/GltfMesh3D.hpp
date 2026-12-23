#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/gltf/Document.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"

namespace haylen::graphics3d {

// Reads a mesh of a glTF document into one mesh of a model: every primitive of triangles, strips or fans becomes a submesh of triangles over vertices of one set of attributes, so primitives that lack an attribute that another holds take the value that changes nothing, while the primitives of points and lines become the points and lines of the mesh, as `GltfStrokes3D` reads them, and those of gaussian splats its cloud.
class GltfMesh3D final {
  public:
    struct Result {
        ModelData3D::Mesh mesh;

        // The clouds of the primitives of points with an octree, which the mesh leaves out.
        std::vector<std::shared_ptr<const PointCloudData3D>> clouds;
        std::size_t skippedPrimitives = 0;
    };

    // Reads the joints and weights of the vertices against a skin of `jointCount` joints, or none for 0, when no node bends the mesh with a skin, and the sets of texture coordinates that the materials of the file, read as those of the model, take. Without materials, the mesh holds the sets 0 and 1 of the file. Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] static Result read(const gltf::Document& document, std::size_t mesh, std::size_t jointCount, std::span<const ModelData3D::Material> materials);

    // Whether a mode joins the vertices into triangles, the vertices of a primitive in the order that it joins them, and the values of an accessor of places, and of one of linear colors. Throw as `gltf::AccessorReader` does.
    [[nodiscard]] static bool drawsTriangles(gltf::Mesh::Primitive::Mode mode) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> readCorners(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::size_t vertices);
    [[nodiscard]] static std::vector<math::Vec3> readVec3(const gltf::Document& document, std::size_t accessor);
    [[nodiscard]] static std::vector<math::Color> readColors(const gltf::Document& document, std::size_t accessor);

    // A primitive of triangles that a mesh draws, with the slot of its material and the sets of texture coordinates of the file that its vertices take.
    struct Part {
        std::size_t mesh = 0;
        std::size_t primitive = 0;
        std::uint32_t slot = 0;
        std::array<std::uint32_t, 2> coordinateSets{0, 1};
    };

    // The levels of detail of a node as the document tells them before their vertices are read: what messages name them, the parts of each level from the finest on, the screen sizes of the levels after the first, the joints of the skin, whether some level gives its vertices more influences than the vertices of a mesh hold, and the sets of texture coordinates that some part holds, so each level read alone holds the attributes of all of them.
    struct Levels {
        std::string owner{};
        std::vector<std::vector<Part>> parts{};
        std::vector<float> screenSizes{};
        std::size_t jointCount = 0;
        bool wideSkin = false;

        // Whether the skin of the mesh stays out of its vertices, as levels that come and go under one mesh need, since the vertices alone tell only the joints that they name.
        bool separateSkin = false;
        bool uv0 = false;
        bool uv1 = false;
    };

    // Lays out the meshes of the levels of detail of `MSFT_lod` on a node as one mesh, with its name, its materials and its weights in the result: the primitives of the first mesh are its submeshes and those of each mesh after it the submeshes of a level of detail with the screen size at its place, a screen size past the meshes adds a level that draws nothing, and each level draws a material with lower levels of `MSFT_lod` with its level of the same place. Throws as `read` does, and for a mesh that draws no triangles.
    [[nodiscard]] static Levels planLevels(const gltf::Document& document, std::size_t node, std::span<const std::size_t> meshes, std::span<const float> screenSizes, std::size_t jointCount, std::span<const ModelData3D::Material> materials, Result& into);

    // Reads the vertices that the levels from the one at `first` on draw into the mesh, and gives the levels before it what that one draws, so a mesh of its lower levels alone draws them wherever a finer one is due. Throws as `read` does.
    static void readLevels(const gltf::Document& document, const Levels& levels, std::size_t first, ModelData3D::Mesh& into);

  private:
    // The joints and weights of the vertices of every part one after another, 8 for each vertex, or none unless a primitive gives its vertices more than one set of joints.
    struct Influences {
        std::vector<std::uint16_t> joints{};
        std::vector<float> weights{};
    };

    static constexpr std::size_t kNarrowInfluences = 4;
    static constexpr std::size_t kWideInfluences = 8;

    [[nodiscard]] static bool hasWideSkin(const gltf::Document& document, std::span<const std::size_t> meshes, std::size_t jointCount);
    static void separateSkin(ModelData3D::Mesh& mesh, std::size_t jointCount);
    static void placeInfluences(ModelData3D::Mesh& mesh, Influences influences, std::size_t count, std::size_t jointCount);
    static void addInfluences(const gltf::Document& document, const Part& part, std::size_t jointCount, std::span<const std::uint32_t> corners, Influences& into);

    // The sets of texture coordinates of the file that a primitive gives its part, which every material that draws it, in every variant and level of detail, takes alike.
    [[nodiscard]] static std::array<std::uint32_t, 2> findCoordinateSets(const gltf::Document& document, std::size_t mesh, std::size_t primitive, std::span<const ModelData3D::Material> materials);
    static void lowerMaterials(const gltf::Document& document, std::size_t level, ModelData3D::Mesh& mesh, std::vector<Part>& parts);

    // Lists the primitives of triangles of a mesh with a slot for the material of each, without the primitives of points and lines.
    [[nodiscard]] static std::vector<Part> listParts(const gltf::Document& document, std::size_t mesh, std::span<const ModelData3D::Material> materials, Result& into);
    [[nodiscard]] static bool anyHasSet(const gltf::Document& document, const Levels& levels, std::size_t set);

    // Reads a part, whose influences past 4 go to `influences` unless it is null.
    [[nodiscard]] static MeshData3D readPart(const gltf::Document& document, const Part& part, std::size_t jointCount, Influences* influences);

    // Takes the vertices that no triangle draws out of a mesh, such as those that only the finer levels of a file with vertices of all levels draw.
    static void dropUnusedVertices(ModelData3D::Mesh& mesh);
    static void readSkin(const gltf::Document& document, std::size_t mesh, std::size_t primitive, std::size_t jointCount, MeshData3D& part);
    static void readTargets(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::span<const std::string> names, MeshData3D& part);
    [[nodiscard]] static std::vector<std::uint32_t> readTriangles(const gltf::Document& document, const gltf::Mesh::Primitive& primitive, std::size_t vertices);
    [[nodiscard]] static MeshData3D join(std::vector<MeshData3D>& parts, std::span<const Part> sources, bool firstSet, bool secondSet, const std::string& owner);
    static void appendTargets(MeshData3D& joined, const MeshData3D& part, const std::vector<bool>& normals, const std::vector<bool>& tangents);
    static void appendOffsets(std::vector<math::Vec3>& values, const std::vector<math::Vec3>& added, std::size_t count);
    [[nodiscard]] static bool anyHas(std::span<const MeshData3D> parts, MeshData3D::Semantic semantic) noexcept;
    [[nodiscard]] static std::vector<std::string> readTargetNames(const gltf::Mesh& mesh);
    [[nodiscard]] static std::vector<math::Vec2> readVec2(const gltf::Document& document, std::size_t accessor);
    [[nodiscard]] static std::vector<math::Vec4> readVec4(const gltf::Document& document, std::size_t accessor);
};

} // namespace haylen::graphics3d
