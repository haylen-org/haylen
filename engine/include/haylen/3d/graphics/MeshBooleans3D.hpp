#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Joins, cuts and intersects closed meshes through a boolean of `haylen.procedural3d.Booleans3D`, such as a tunnel dug into a hill or a window cut into a wall. It checks that both meshes are solids and gives every face of the result the material, the normals and the other attributes of the triangle that it comes from. It runs on any thread.
class MeshBooleans3D final {
  public:
    using Operation = procedural3d::Boolean3DClient::Operation;

    // The most triangles of both meshes together, which bounds the time and the memory of a boolean.
    static constexpr std::size_t kMaxTriangles = std::size_t{1} << 20;

    // The operation, the transform that places the second mesh in the space of the first one, and the material slot that the faces of the second mesh take, while they keep their own slots, after those of the first mesh, without one.
    struct Options {
        Operation operation = Operation::Union;
        math::Mat4 transform = math::Mat4::identity();
        std::optional<std::uint32_t> material{};
    };

    MeshBooleans3D() = delete;

    // Returns the first level of detail of the combined meshes with a submesh for each material slot, or a mesh without vertices where nothing is left. The faces that the second mesh cuts into the first one turn around, since they are the walls of the hole. The morph targets, the levels of detail and the barycentric coordinates stay behind. Throws `std::invalid_argument` as `MeshTools3D::merge` does, for more triangles than `kMaxTriangles`, a transform that flattens the second mesh, a mesh whose triangles leave an edge open or face into the space that they close, and for meshes that the boolean refuses.
    [[nodiscard]] static MeshData3D combine(const MeshData3D& first, const MeshData3D& second, const Options& options, procedural3d::Boolean3DClient boolean);

  private:
    // A point this close to an edge of its triangle, as a share of the triangle, lies on the edge, so the triangles on both sides give it the same attributes.
    static constexpr double kEdgeShare = 1e-4;

    // The points of a mesh, with one point for the vertices that share a position, the corners of its triangles with an area and the triangle of the mesh that each one is.
    struct Solid {
        std::vector<HaylenVec3> points{};
        std::vector<std::uint32_t> corners{};
        std::vector<std::uint32_t> sources{};
    };

    struct Result {
        std::vector<math::Vec3> points{};
        std::vector<procedural3d::Boolean3DClient::Face> faces{};
    };

    [[nodiscard]] static std::size_t countTriangles(const MeshData3D& mesh);
    [[nodiscard]] static Solid makeSolid(const MeshData3D& mesh, std::size_t from, std::size_t to, std::string_view name);
    static void checkClosed(const Solid& solid, std::string_view name);
    static void checkFacesOut(const Solid& solid, std::string_view name);
    static void turnAround(MeshData3D& mesh, std::size_t firstVertex);

    // Returns the vertex of a corner of the result, which is a vertex of its triangle where they share the position and a new one that blends them anywhere else.
    [[nodiscard]] static std::uint32_t placeVertex(MeshData3D& mesh, const std::array<std::uint32_t, 3>& triangle, math::Vec3 position);
    static void appendPoint(void* user, const void* item) noexcept;
    static void appendFace(void* user, const void* item) noexcept;
    [[nodiscard]] static double dot(math::DVec3 lhs, math::DVec3 rhs) noexcept;
    [[nodiscard]] static math::DVec3 cross(math::DVec3 lhs, math::DVec3 rhs) noexcept;
};

} // namespace haylen::graphics3d
