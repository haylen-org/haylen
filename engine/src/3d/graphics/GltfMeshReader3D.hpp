#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/GltfVertices3D.hpp"
#include "haylen/3d/gltf/GltfDocument3D.hpp"
#include "haylen/3d/graphics/ModelData3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"

namespace haylen::graphics3d {

// Reads a mesh of a glTF document into one mesh of a model: every primitive of triangles, strips or fans becomes a submesh of triangles over vertices of one set of attributes, so primitives that lack an attribute that another holds take the value that changes nothing, while the primitives of points and lines become the points and lines of the mesh, as `GltfStrokes3D` reads them, and those of gaussian splats its cloud.
class GltfMeshReader3D final {
  public:
    struct Result {
        ModelData3D::Mesh mesh;

        // The clouds of the primitives of points with an octree, which the mesh leaves out.
        std::vector<std::shared_ptr<const PointCloudData3D>> clouds;
        std::size_t skippedPrimitives = 0;
    };

    // Reads the joints and weights of the vertices against a skin of `jointCount` joints, or none for 0, when no node bends the mesh with a skin, and the sets of texture coordinates that the materials of the file, read as those of the model, take. Without materials, the mesh holds the sets 0 and 1 of the file. Throws as `ModelData3D::fromGltf` does.
    [[nodiscard]] static Result read(const gltf::GltfDocument3D& document, std::size_t mesh, std::size_t jointCount, std::span<const ModelData3D::Material> materials);

    // Reads the vertices from a reader of the vertices of several meshes, which decodes what they share once.
    [[nodiscard]] static Result read(const gltf::GltfDocument3D& document, std::size_t mesh, std::size_t jointCount, std::span<const ModelData3D::Material> materials, GltfVertices3D& vertices);

    // Whether a primitive draws triangles of its mesh, while the points of gaussian splats belong to its cloud.
    [[nodiscard]] static bool isPart(const gltf::GltfMesh3D::Primitive& primitive) noexcept;

    // Whether a mode joins the vertices into triangles, the vertices of a primitive in the order that it joins them, and the values of an accessor of places, and of one of linear colors. Throw as `gltf::AccessorReader3D` does.
    [[nodiscard]] static bool drawsTriangles(gltf::GltfMesh3D::Primitive::Mode mode) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> readCorners(const gltf::GltfDocument3D& document, const gltf::GltfMesh3D::Primitive& primitive, std::size_t vertices);
    [[nodiscard]] static std::vector<math::Vec3> readVec3(const gltf::GltfDocument3D& document, std::size_t accessor);
    [[nodiscard]] static std::vector<math::Color> readColors(const gltf::GltfDocument3D& document, std::size_t accessor);

    // A primitive of triangles that a mesh draws, with the slot of its material and the sets of texture coordinates of the file that its vertices take.
    struct Part {
        std::size_t mesh = 0;
        std::size_t primitive = 0;
        std::uint32_t slot = 0;
        std::array<std::uint32_t, 2> coordinateSets{0, 1};
    };

    // A part of a lower level that draws the vertices of a part of the finest one: its place among the parts of all levels, the place of that part and its corners.
    struct SharedPart {
        std::size_t place = 0;
        std::size_t owner = 0;
        std::vector<std::uint32_t> corners;
    };

    // The levels of detail of a node as the document tells them before their vertices are read: what messages name them, the parts of each level from the finest on, the screen sizes of the levels after the first, the joints of the skin, whether some level gives its vertices more influences than the vertices of a mesh hold, and the sets of texture coordinates that some part holds, so each level read alone holds the attributes of all of them.
    struct Levels {
        std::string owner{};
        std::vector<std::vector<Part>> parts{};
        std::vector<float> screenSizes{};
        std::vector<float> errors{};

        // The triangles of each level, which a mesh that loads only its lower levels does not hold.
        std::vector<std::uint32_t> triangles{};
        std::size_t jointCount = 0;
        bool wideSkin = false;

        // Whether the skin of the mesh stays out of its vertices, as levels that come and go under one mesh need, since the vertices alone tell only the joints that they name.
        bool separateSkin = false;
        bool uv0 = false;
        bool uv1 = false;
    };

    // Lays out the meshes of the levels of detail of `MSFT_lod` on a node as one mesh, with its name, its materials and its weights in the result: the primitives of the first mesh are its submeshes and those of each mesh after it the submeshes of a level of detail with the screen size at its place, a screen size past the meshes adds a level that draws nothing, and each level draws a material with lower levels of `MSFT_lod` with its level of the same place, in the slot of the finest level that holds the same material. Throws as `read` does, and for a mesh that draws no triangles.
    [[nodiscard]] static Levels planLevels(const gltf::GltfDocument3D& document, std::size_t node, std::span<const std::size_t> meshes, std::span<const float> screenSizes, std::span<const float> errors, std::size_t jointCount, std::span<const ModelData3D::Material> materials, Result& into);

    // Reads the vertices that the levels from the one at `first` on draw into the mesh, and gives the levels before it what that one draws, so a mesh of its lower levels alone draws them wherever a finer one is due. Throws as `read` does.
    static void readLevels(const gltf::GltfDocument3D& document, const Levels& levels, std::size_t first, ModelData3D::Mesh& into);

    // Whether two parts hold the same vertices, as the levels that a build adds to a mesh do. A flat one gives each of its corners a vertex of its own, so it shares none.
    [[nodiscard]] static bool sharesVertices(const gltf::GltfDocument3D& document, const Part& part, const Part& other);

    // The triangles that a mesh of the document draws, in lists, strips and fans.
    [[nodiscard]] static std::uint32_t countTriangles(const gltf::GltfDocument3D& document, std::size_t mesh);

  private:
    [[nodiscard]] static bool hasWideSkin(const gltf::GltfDocument3D& document, std::span<const std::size_t> meshes, std::size_t jointCount);
    static void separateSkin(ModelData3D::Mesh& mesh, std::size_t jointCount);
    static void placeInfluences(ModelData3D::Mesh& mesh, GltfVertices3D::Influences influences, std::size_t count, std::size_t jointCount);

    // The sets of texture coordinates of the file that a primitive gives its part, which every material that draws it, in every variant and level of detail, takes alike.
    [[nodiscard]] static std::array<std::uint32_t, 2> findCoordinateSets(const gltf::GltfDocument3D& document, std::size_t mesh, std::size_t primitive, std::span<const ModelData3D::Material> materials);

    // The material that a part draws and the one of each variant.
    struct Look {
        std::optional<std::size_t> material{};
        std::vector<std::optional<std::size_t>> variants{};
    };

    [[nodiscard]] static Look findLook(const gltf::GltfDocument3D& document, const Part& part, std::size_t level);

    // A slot for the look of a part, and the slot of the mesh that already holds the look of a part of a lower level, so the materials that an app gives the parts of the finest level reach every level.
    [[nodiscard]] static std::uint32_t addSlot(const Look& look, ModelData3D::Mesh& mesh);
    [[nodiscard]] static std::optional<std::uint32_t> findSlot(const gltf::GltfDocument3D& document, std::span<const Part> finest, const Part& part, const Look& look, const ModelData3D::Mesh& mesh);

    // Lists the primitives of triangles of a mesh, whose materials have no slot yet, without the primitives of points and lines.
    [[nodiscard]] static std::vector<Part> listParts(const gltf::GltfDocument3D& document, std::size_t mesh, std::span<const ModelData3D::Material> materials);
    [[nodiscard]] static bool anyHasSet(const gltf::GltfDocument3D& document, const Levels& levels, std::size_t set);
    [[nodiscard]] static MeshData3D join(std::vector<MeshData3D>& parts, std::span<const Part> sources, bool firstSet, bool secondSet, const std::string& owner);
    static void appendTargets(MeshData3D& joined, std::span<MeshData3D::MorphTarget> sources, std::size_t count, const std::vector<bool>& normals, const std::vector<bool>& tangents);

    // Adds values at the end of others, which the first ones become as they are.
    template <typename Value> static void append(std::vector<Value>& values, std::vector<Value> added);
    [[nodiscard]] static bool anyHas(std::span<const MeshData3D> parts, MeshData3D::Semantic semantic) noexcept;
};

} // namespace haylen::graphics3d
