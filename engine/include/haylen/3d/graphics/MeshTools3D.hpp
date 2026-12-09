#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Works on meshes of the CPU: joins, welds, reindexes, splits, simplifies, subdivides and optimizes them, poses them, samples points on them, wraps points in a convex hull, bends them along curves, sculpts them and measures them. Every tool reads its inputs and returns new data, except `sculpt` and `undo`, which change the mesh they take, so tools run on the job system on copies while the frame thread draws. Every tool checks the meshes it takes as `MeshData3D::validate` does and throws `std::invalid_argument` with a sentence for what is wrong.
class MeshTools3D final {
  public:
    // The most vertices that a tool makes, which bounds the memory that a count asks for.
    static constexpr std::size_t kMaxVertices = std::size_t{1} << 24;

    // How subdivision smooths: Loop splits each triangle into four, and Catmull-Clark splits each triangle into three quads of two triangles each.
    enum class Subdivision : std::uint8_t {
        Loop,
        CatmullClark,
    };

    // What a stroke of sculpting does to the vertices under its brush: pulls them along its direction, smooths them toward their neighbors, flattens them onto the plane under the brush, inflates them along their normals or pinches them toward its center.
    enum class Brush : std::uint8_t {
        Pull,
        Smooth,
        Flatten,
        Inflate,
        Pinch,
    };

    // Vertices weld where their positions lie within the tolerance, in meters, and their other attributes differ by no more than the attribute tolerance, so a seam of texture coordinates stays apart while the attribute tolerance stays small. The welded vertex keeps the attributes of the first of them.
    struct WeldOptions {
        float tolerance = 1e-4F;
        float attributeTolerance = 1e-4F;
    };

    // The simplification keeps the share of the triangles of the ratio, unless that moves the surface farther than the error, a share of the size of the mesh or meters when `absoluteError` is true, and keeps the edges that only one triangle holds in place when `lockBorder` is true.
    struct SimplifyOptions {
        float ratio = 0.5F;
        float maxError = 0.01F;
        bool absoluteError = false;
        bool lockBorder = false;
    };

    // The simplified mesh and the error that the simplification reached, in the unit of the error of the options.
    struct Simplified {
        MeshData3D mesh{};
        float error = 0.0F;
    };

    // The levels of detail that `generateLods` makes, each with the ratio of the triangles of the level before it and the share of the narrower side of the view below which it draws, which halves from the first screen size on.
    struct LodOptions {
        int levels = 3;
        float ratio = 0.5F;
        float maxError = 0.05F;
        float screenSize = 0.5F;
        bool lockBorder = false;
    };

    // A small cluster of the triangles of a mesh: its vertices and triangles in the lists of the meshlets, the sphere around it and the cone of the directions its triangles face, whose cutoff is the cosine of the angle past which a view along the axis sees none of them.
    struct Meshlet {
        std::uint32_t vertexOffset = 0;
        std::uint32_t triangleOffset = 0;
        std::uint32_t vertexCount = 0;
        std::uint32_t triangleCount = 0;
        math::Sphere bounds{};
        math::Vec3 coneAxis{};
        float coneCutoff = 0.0F;
    };

    // The meshlets, the vertices of the mesh that each names, and three corners for each triangle, each a place among the vertices of its meshlet.
    struct Meshlets {
        std::vector<Meshlet> meshlets{};
        std::vector<std::uint32_t> vertices{};
        std::vector<std::uint8_t> triangles{};
    };

    // The points to sample and the seed that makes the same points again. A point lands on a triangle by the share of its area, times the mean of the weights of its corners when there are weights, one for each vertex, such as the density of grass painted into a channel of the colors.
    struct SampleOptions {
        std::size_t count = 100;
        std::uint64_t seed = 1;
        std::vector<float> weights{};
    };

    // A point on the surface, with the normal, the texture coordinates and the triangle at that point.
    struct Sample {
        math::Vec3 position{};
        math::Vec3 normal{};
        math::Vec2 uv{};
        std::uint32_t triangle = 0;
    };

    // The bend lays the length of the mesh along `-z` onto the curve from `offset` meters along it, with `x` along the binormal and `y` along the normal of the frames of the curve, so a straight curve along `-z` from the origin keeps the mesh as it is. With `stretch`, the length of the mesh fills the whole curve.
    struct BendOptions {
        float offset = 0.0F;
        bool stretch = false;
    };

    // A stroke of a brush: its center and radius in meters, its strength, in meters of travel at its center, and its direction, which only the pull takes, or the mean normal under the brush without one.
    struct Stroke {
        Brush brush = Brush::Pull;
        math::Vec3 center{};
        float radius = 0.5F;
        float strength = 0.1F;
        std::optional<math::Vec3> direction{};
    };

    // What a stroke changed, which `undo` puts back: the vertices, and their positions, normals and tangents before the stroke, where a mesh without normals or tangents keeps those empty.
    struct SculptUndo {
        std::vector<std::uint32_t> vertices{};
        std::vector<math::Vec3> positions{};
        std::vector<math::Vec3> normals{};
        std::vector<math::Vec4> tangents{};
    };

    // The bytes that a mesh holds on the CPU and the bytes that its buffers take on the GPU, with indices of 16 bits where every vertex fits in them.
    struct ByteSize {
        std::size_t cpu = 0;
        std::size_t gpu = 0;
    };

    // The vertices interleaved: the bytes, the bytes from one vertex to the next and where each attribute lies in a vertex.
    struct Interleaved {
        std::vector<std::byte> bytes{};
        std::size_t stride = 0;
        std::vector<MeshData3D::VertexStream> streams{};
    };

    // The texture coordinates of a lightmap: the size of its square image in texels and the texels between the charts.
    struct UnwrapOptions {
        int resolution = 1024;
        int padding = 2;
    };

    // Joins the meshes, each placed by the transform at its place, or as it is past the transforms. The joined mesh has every attribute that one of them has, with a normal along `+y`, a tangent along `+x`, texture coordinates of 0 and a white color for the vertices of the meshes that lack one, and keeps the submeshes of each mesh, whose material slots follow the slots of the meshes before it, so the materials of the joined mesh are those of each mesh one after another. Throws `std::invalid_argument` for no meshes, more transforms than meshes, a mesh with joints next to one without, or more vertices than `kMaxVertices`. The levels of detail and the morph targets stay behind.
    [[nodiscard]] static MeshData3D merge(std::span<const MeshData3D> meshes, std::span<const math::Mat4> transforms);

    // Throws `std::invalid_argument` also for a tolerance that is not a finite number of 0 or more.
    [[nodiscard]] static MeshData3D weld(const MeshData3D& mesh, const WeldOptions& options);

    // Gives every corner of the triangles a vertex of its own.
    [[nodiscard]] static MeshData3D deindex(const MeshData3D& mesh);

    // Shares a vertex among the corners whose attributes are the same, and keeps the order in which the corners first name them.
    [[nodiscard]] static MeshData3D reindex(const MeshData3D& mesh);

    // Returns a mesh of each submesh, with the vertices it names and its material slot.
    [[nodiscard]] static std::vector<MeshData3D> splitSubmeshes(const MeshData3D& mesh);

    // Turns the indices of a strip of triangles into a list of triangles that all face the way the first one does, without the triangles that repeat a vertex. Throws `std::invalid_argument` for fewer than 3 indices.
    [[nodiscard]] static std::vector<std::uint32_t> stripToList(std::span<const std::uint32_t> strip);

    // Throws `std::invalid_argument` also for no attributes, one that repeats or one the mesh does not have.
    [[nodiscard]] static Interleaved interleave(const MeshData3D& mesh, std::span<const MeshData3D::Semantic> semantics);

    // Throws `std::invalid_argument` also for a ratio outside 0 to 1 or an error that is not a finite number of 0 or more.
    [[nodiscard]] static Simplified simplify(const MeshData3D& mesh, const SimplifyOptions& options);

    // Returns the mesh with levels of detail simplified from it over the indices of the mesh, which follow its first level, and stops at the first level that cannot get simpler. Throws `std::invalid_argument` also for fewer than 1 level, more than 8, or a ratio or screen size outside 0 to 1.
    [[nodiscard]] static MeshData3D generateLods(const MeshData3D& mesh, const LodOptions& options);

    // Orders the triangles of each submesh for the cache of vertices of the GPU and against overdraw, and the vertices in the order the triangles first name them.
    [[nodiscard]] static MeshData3D optimize(const MeshData3D& mesh);

    // Splits the triangles into meshlets of at most the vertices and triangles that mesh shaders and clusters take. Throws `std::invalid_argument` also for at most 3 vertices, more than 256 vertices or 512 triangles, or a cone weight outside 0 to 1.
    [[nodiscard]] static Meshlets buildMeshlets(const MeshData3D& mesh, std::size_t maxVertices = 64, std::size_t maxTriangles = 124, float coneWeight = 0.25F);

    // Subdivides the mesh as many times as the iterations say, which smooth its positions while its other attributes take the means of the corners. The edges that one triangle holds stay on their curve, so an open mesh keeps its outline, and a seam of vertices with the same positions stays closed. The normals and tangents come again from the smooth positions when the mesh has them. Throws `std::invalid_argument` also for iterations outside 1 to 6.
    [[nodiscard]] static MeshData3D subdivide(const MeshData3D& mesh, Subdivision scheme, int iterations);

    // Splits the edges longer than the length in meters at their middles until none is longer, and the triangles around them with them, so no crack opens. Throws `std::invalid_argument` also for a length that is not a finite number above 0.
    [[nodiscard]] static MeshData3D tessellate(const MeshData3D& mesh, float maxEdgeLength);

    // Throws `std::invalid_argument` also for more points than `kMaxVertices`, weights of another count than the vertices, a weight that is not a finite number of 0 or more, or a surface without area or weight.
    [[nodiscard]] static std::vector<Sample> samplePoints(const MeshData3D& mesh, const SampleOptions& options);

    // The smallest convex solid around the points, with flat faces that face out. Throws `std::invalid_argument` for points that are not finite or that lie on one plane.
    [[nodiscard]] static MeshData3D convexHull(std::span<const math::Vec3> points);

    // Throws `std::invalid_argument` also for an offset that is not finite.
    [[nodiscard]] static MeshData3D bend(const MeshData3D& mesh, const math::Spline3D& curve, const BendOptions& options);

    // Moves the vertices under the brush and the normals around them, and returns what `undo` needs to put them back. Throws `std::invalid_argument` also for a center or direction that is not finite, a direction of length 0, or a radius or strength that is not a finite number above 0.
    static SculptUndo sculpt(MeshData3D& mesh, const Stroke& stroke);
    static void undo(MeshData3D& mesh, const SculptUndo& undo);

    // Returns the mesh in the pose of the weights of its morph targets, one for each target, and of the palette of its skin, one matrix for each joint, which its joints and weights blend, as tools need for picking, bakes and exports. An empty palette leaves the skin out, and the posed mesh keeps no morph targets and no skin, so nothing poses it twice. Throws `std::invalid_argument` also for weights of another count than the targets, a palette of a mesh without joints or a joint past the palette.
    [[nodiscard]] static MeshData3D pose(const MeshData3D& mesh, std::span<const float> morphWeights, std::span<const math::Mat4> palette);

    // Gives the mesh texture coordinates of a lightmap in `uv1`, charts of its triangles packed into one square without overlap with the padding around each, splitting the vertices on the edges of the charts, where the triangles of the levels of detail take charts of their own. Throws `std::invalid_argument` also for a resolution outside 64 to 8192, padding outside 0 to 64, or charts that do not fit one square of the resolution.
    [[nodiscard]] static MeshData3D unwrap(const MeshData3D& mesh, const UnwrapOptions& options);

    [[nodiscard]] static ByteSize getByteSize(const MeshData3D& mesh);

  private:
    // The triangles of a mesh over its positions, where the vertices of one position share it, with the triangles around each edge and the neighbors of each position, which subdivision and sculpting build on.
    class Topology;

    static void checkCount(std::size_t vertices, const char* what);
    [[nodiscard]] static bool anyHas(std::span<const MeshData3D> meshes, MeshData3D::Semantic semantic) noexcept;
    [[nodiscard]] static std::vector<std::uint32_t> getIndices(const MeshData3D& mesh);
    [[nodiscard]] static MeshData3D gather(const MeshData3D& mesh, std::span<const std::uint32_t> vertices);
    static void copyVertex(const MeshData3D& from, std::uint32_t vertex, MeshData3D& to);
    static void blendVertex(MeshData3D& mesh, std::span<const std::pair<std::uint32_t, float>> parts, math::Vec3 position);
    [[nodiscard]] static std::vector<MeshData3D::Submesh> getRanges(const MeshData3D& mesh);
    [[nodiscard]] static std::vector<std::byte> packVertices(const MeshData3D& mesh, std::size_t& stride);
    static void refreshNormals(MeshData3D& mesh, bool tangents);
    [[nodiscard]] static MeshData3D subdivideOnce(const MeshData3D& mesh, Subdivision scheme);
    [[nodiscard]] static bool attributesMatch(const MeshData3D& mesh, std::uint32_t lhs, std::uint32_t rhs, float tolerance) noexcept;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::MeshTools3D::Subdivision> {
    using Value = haylen::graphics3d::MeshTools3D::Subdivision;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"loop", Value::Loop}, {"catmullClark", Value::CatmullClark}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::MeshTools3D::Brush> {
    using Value = haylen::graphics3d::MeshTools3D::Brush;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"pull", Value::Pull}, {"smooth", Value::Smooth}, {"flatten", Value::Flatten}, {"inflate", Value::Inflate}, {"pinch", Value::Pinch}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
