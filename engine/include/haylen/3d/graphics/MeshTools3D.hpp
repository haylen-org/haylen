#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// Works on meshes of the CPU: joins, welds, reindexes, splits, interleaves, simplifies, subdivides and optimizes them, poses them, samples points on them, wraps points in a convex hull, bends them along curves, sculpts them, unwraps and finishes their lightmaps and measures them. Every tool reads its inputs and returns new data, except `sculpt` and `undo`, which change the mesh they take, and `dilateLightmap` and `stitchLightmap`, which change the texels they take, so tools run on the job system on copies while the frame thread draws. Every tool checks the meshes it takes as `MeshData3D::validate` does and throws `std::invalid_argument` with a sentence for what is wrong.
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
        math::Sphere3D bounds{};
        math::Vec3 coneAxis{};
        float coneCutoff = 0.0F;
    };

    // The meshlets, the vertices of the mesh that each names, and three corners for each triangle, each a place among the vertices of its meshlet.
    struct Meshlets {
        std::vector<Meshlet> meshlets{};
        std::vector<std::uint32_t> vertices{};
        std::vector<std::uint8_t> triangles{};
    };

    // An edge whose two faces meet at less than the angle in radians draws no line, such as the diagonal that splits a flat quad for a small angle, while an angle of 0 draws every edge.
    struct BarycentricOptions {
        float edgeAngle = 0.0F;
    };

    // The mesh with its barycentric coordinates and the vertex of the mesh before it that each of its vertices copies, which moves the data that lives beside a mesh, such as the skin weights of 8 influences.
    struct WithBarycentrics {
        MeshData3D mesh{};
        std::vector<std::uint32_t> sources{};
    };

    // The points to sample and the seed that makes the same points again. A point lands on a triangle by the share of its area, times the mean of the weights of its corners when there are weights, one for each vertex, such as the density of grass painted into a channel of the colors.
    struct SampleOptions {
        std::size_t count = 100;
        std::uint64_t seed = 1;
        std::vector<float> weights{};
    };

    // A point on the surface, with the normal, the texture coordinates and the triangle of the indices at that point.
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

    // An attribute to interleave, in the format of its values.
    struct InterleavedAttribute {
        MeshData3D::Semantic semantic = MeshData3D::Semantic::Position;
        MeshData3D::Format format = MeshData3D::Format::Full;
    };

    // A mesh that a merge places by a transform, and the slot of the joined mesh that each of its material slots takes, or none for slots of its own. The mesh and the slots live until the merge returns, and many places may name one mesh, such as the tiles of a map.
    struct PlacedMesh {
        const MeshData3D* mesh = nullptr;
        math::Mat4 transform = math::Mat4::identity();
        std::span<const std::uint32_t> slots{};
    };

    // The texture coordinates of a lightmap: the side of its image in texels, the texels between the charts and the texels that a meter of the surface takes, where 0 takes as many as fill a square image of that side, and a density above 0 packs the charts into an image as small as they need, whose sides reach up to it.
    struct UnwrapOptions {
        int resolution = 1024;
        int padding = 2;
        float density = 0.0F;
    };

    // The mesh with the texture coordinates of a lightmap and the size of the image that they lie in, in texels.
    struct Unwrapped {
        MeshData3D mesh{};
        int width = 0;
        int height = 0;
    };

    // The light that a bake wrote for the texture coordinates of `uv1`: its size in texels and four floats for each texel, the top row first.
    struct Lightmap {
        int width = 0;
        int height = 0;
        std::span<float> texels{};
    };

    // How many times the stitch of a lightmap goes over the seams, and the angle in radians between the normals of both sides past which an edge is a corner of the surface, whose light may differ.
    struct StitchOptions {
        int iterations = 32;
        float smoothingAngle = 0.35F;
    };

    // Joins the meshes, each placed by the transform at its place, or as it is past the transforms. The joined mesh has every attribute that one of them has, with a normal along `+y`, a tangent along `+x`, texture coordinates of 0, a white color and barycentric coordinates without lines for the vertices of the meshes that lack one. The material slots of each mesh follow the slots of the meshes before it, so the materials of the joined mesh are those of each mesh one after another. The triangles of one slot become one submesh, which draws at once, the submeshes stand in the order of their slots, and a slot without triangles has none. Throws `std::invalid_argument` for no meshes, more transforms than meshes, a mesh with joints next to one without, or more vertices than `kMaxVertices`. The levels of detail and the morph targets stay behind.
    [[nodiscard]] static MeshData3D merge(std::span<const MeshData3D> meshes, std::span<const math::Mat4> transforms);

    // Joins placed meshes like the other `merge`, without a copy of each mesh. Meshes whose `slots` name one slot share the submesh of it, so a wall of 500 blocks of one stone draws at once, and a mesh without `slots` takes the slots after every one that the meshes before it take. Throws `std::invalid_argument` also for a place without a mesh, for `slots` of another count than the material slots of their mesh, for a slot past the ones that 32 bits count and for more indices than 32 bits count.
    [[nodiscard]] static MeshData3D merge(std::span<const PlacedMesh> meshes);

    // Returns an empty mesh when no triangle keeps an area. Throws `std::invalid_argument` also for a tolerance that is not a finite number of 0 or more.
    [[nodiscard]] static MeshData3D weld(const MeshData3D& mesh, const WeldOptions& options);

    // Gives every corner of the triangles a vertex of its own.
    [[nodiscard]] static MeshData3D deindex(const MeshData3D& mesh);

    // Shares a vertex among the corners whose attributes are the same, and keeps the order in which the corners first name them.
    [[nodiscard]] static MeshData3D reindex(const MeshData3D& mesh);

    // Returns a mesh of each submesh, with the vertices it names and its material slot, which is empty for a submesh without triangles.
    [[nodiscard]] static std::vector<MeshData3D> splitSubmeshes(const MeshData3D& mesh);

    // Returns a mesh of each connected part of the surface, such as the tires, the doors and the windows of a car that came as one mesh, in the order of their first triangles. Triangles that share a position belong to one part, so a seam of texture coordinates or a hard edge splits nothing. Each part keeps its submeshes with their material slots and its morph targets, and no level of detail.
    [[nodiscard]] static std::vector<MeshData3D> separate(const MeshData3D& mesh);

    // Turns the indices of a strip of triangles into a list of triangles that all face the way the first one does, without the triangles that repeat a vertex. Throws `std::invalid_argument` for fewer than 3 indices.
    [[nodiscard]] static std::vector<std::uint32_t> stripToList(std::span<const std::uint32_t> strip);

    // Lays the attributes out side by side in each vertex in their order, each in its format, so quantized vertices take less memory in files, in the network and in the buffers of a renderer that reads them. A normal or a tangent keeps its direction alone in the formats without floats, and the weights of a skin add up to one in them. `MeshData3D::readVertices` reads the bytes back by their streams. Throws `std::invalid_argument` also for no attributes, one that repeats, one the mesh does not have, a format that an attribute does not take or a value past the range of its format.
    [[nodiscard]] static Interleaved interleave(const MeshData3D& mesh, std::span<const InterleavedAttribute> attributes);

    // Throws `std::invalid_argument` also for a ratio outside 0 to 1 or an error that is not a finite number of 0 or more.
    [[nodiscard]] static Simplified simplify(const MeshData3D& mesh, const SimplifyOptions& options);

    // Returns the mesh with levels of detail simplified from it over the indices of the mesh, which follow its first level, and stops at the first level that cannot get simpler. Throws `std::invalid_argument` also for fewer than 1 level, more than 8, or a ratio or screen size outside 0 to 1.
    [[nodiscard]] static MeshData3D generateLods(const MeshData3D& mesh, const LodOptions& options);

    // Orders the triangles of each submesh for the cache of vertices of the GPU and against overdraw, and the vertices in the order the triangles first name them.
    [[nodiscard]] static MeshData3D optimize(const MeshData3D& mesh);

    // Splits the triangles into meshlets of at most the vertices and triangles that mesh shaders and clusters take. Throws `std::invalid_argument` also for at most 3 vertices, more than 256 vertices or 512 triangles, or a cone weight outside 0 to 1.
    [[nodiscard]] static Meshlets buildMeshlets(const MeshData3D& mesh, std::size_t maxVertices = 64, std::size_t maxTriangles = 124, float coneWeight = 0.25F);

    // Subdivides the mesh as many times as the iterations say, which smooth its positions while its other attributes take the means of the corners. The edges that one triangle holds stay on their curve, so an open mesh keeps its outline, and a seam of vertices with the same positions stays closed. The normals and tangents come again from the smooth positions when the mesh has them. A triangle with two corners at one position covers nothing and leaves the mesh. Throws `std::invalid_argument` also for iterations outside 1 to 6 and for a mesh of such triangles alone.
    [[nodiscard]] static MeshData3D subdivide(const MeshData3D& mesh, Subdivision scheme, int iterations);

    // Splits the edges longer than the length in meters at their middles until none is longer, and the triangles around them with them, so no crack opens. Throws `std::invalid_argument` also for a length that is not a finite number above 0.
    [[nodiscard]] static MeshData3D tessellate(const MeshData3D& mesh, float maxEdgeLength);

    // Gives the corners of each triangle, of every level of detail, the coordinates that the wireframe of a material and the shaders of apps find the edges with, splitting only the vertices whose triangles do not agree on theirs. The tools that make other triangles, `simplify`, `generateLods`, `subdivide` and `tessellate`, take the coordinates out, so a mesh takes them last. Throws `std::invalid_argument` also for an angle outside 0 to pi.
    [[nodiscard]] static WithBarycentrics addBarycentrics(const MeshData3D& mesh, const BarycentricOptions& options);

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

    // Poses a mesh whose joints and weights live beside it, such as those of 8 influences for each vertex. Throws `std::invalid_argument` also for weights of another count of vertices than the mesh and a palette of another size than their joints.
    [[nodiscard]] static MeshData3D pose(const MeshData3D& mesh, std::span<const float> morphWeights, const animation3d::SkinWeights3D& skin, std::span<const math::Mat4> palette);

    // Gives the mesh texture coordinates of a lightmap in `uv1`, charts of its triangles packed into one image without overlap with the padding between them, splitting the vertices on the edges of the charts, where the triangles of the levels of detail take charts of their own. Throws `std::invalid_argument` also for a resolution outside 64 to 8192, padding outside 0 to 64, a density that is negative or not finite, or charts that do not fit one square of the resolution.
    [[nodiscard]] static Unwrapped unwrap(const MeshData3D& mesh, const UnwrapOptions& options);

    // Fills the texels of a lightmap around the charts of `uv1`, as many texels out as the distance, from the texels that the charts cover, so the samples at the edge of a chart and the mipmaps never mix in texels that no bake wrote. Throws `std::invalid_argument` also for a mesh without second texture coordinates, a size outside 1 to 8192, texels of another count or a distance outside 1 to 64.
    static void dilateLightmap(const MeshData3D& mesh, const Lightmap& lightmap, int distance = 4);

    // Moves the texels around the edges of the surface that two charts share, as little as it takes, until both sides of each edge sample the same light, so no line shows where a smooth surface goes from one chart to the next. A lightmap takes its dilation first, since the samples along an edge read the texels around the charts too. Throws `std::invalid_argument` as `dilateLightmap` does, and for iterations outside 1 to 1024 or an angle outside 0 to pi.
    static void stitchLightmap(const MeshData3D& mesh, const Lightmap& lightmap, const StitchOptions& options);

    // Encodes the light of a lightmap of the width and the height, four floats for each texel, the top row first, as the image that the option `lightMap` of a material reads, its light over the range as RGBM: the colors times the fourth power of the alpha times the range give the light back, in steps of less than one part in a hundred down to a millionth of the range, and light above the range stays at the range. A texture takes the image as linear values. Throws `std::invalid_argument` for a size or texels as `dilateLightmap` does, and for a range that is not a finite number above 0.
    [[nodiscard]] static graphics::Image encodeLightmap(int width, int height, std::span<const float> texels, float range = 8.0F);

    [[nodiscard]] static ByteSize getByteSize(const MeshData3D& mesh);

    // Appends a vertex at the position whose attributes blend the vertices of the parts by their weights, where the skin and the sign of the tangent come from the heaviest part, since joints do not blend. The parts name vertices of the mesh, one or more, and the mesh has no barycentric coordinates.
    static void blendVertex(MeshData3D& mesh, std::span<const std::pair<std::uint32_t, float>> parts, math::Vec3 position);

  private:
    // How often the charts of a lightmap pack again with fewer texels for each meter before a square image counts as too small for them.
    static constexpr int kPackAttempts = 16;

    static void checkCount(std::size_t vertices, const char* what);
    [[nodiscard]] static bool anyHas(std::span<const PlacedMesh> meshes, MeshData3D::Semantic semantic) noexcept;

    // The slot that each submesh with triangles of the meshes of a merge takes, one mesh after another, and the submeshes of the joined mesh by their slots.
    struct MergedSlots {
        std::vector<std::uint32_t> slots;
        std::map<std::uint32_t, MeshData3D::Submesh> submeshes;
        std::size_t indexCount = 0;
    };

    [[nodiscard]] static MergedSlots placeSlots(std::span<const PlacedMesh> meshes);
    [[nodiscard]] static std::vector<std::uint32_t> getIndices(const MeshData3D& mesh);
    [[nodiscard]] static MeshData3D gather(const MeshData3D& mesh, std::span<const std::uint32_t> vertices);
    [[nodiscard]] static std::uint32_t findPart(std::span<std::uint32_t> parents, std::uint32_t vertex) noexcept;
    static void copyVertex(const MeshData3D& from, std::uint32_t vertex, MeshData3D& to);
    [[nodiscard]] static std::vector<MeshData3D::Submesh> getRanges(const MeshData3D& mesh);
    [[nodiscard]] static std::vector<std::byte> packVertices(const MeshData3D& mesh, std::size_t& stride);
    [[nodiscard]] static bool isLightmapSeam(const MeshData3D& mesh, const std::array<std::uint32_t, 2>& first, const std::array<std::uint32_t, 2>& second, float leastCosine) noexcept;
    [[nodiscard]] static std::vector<std::uint8_t> findFlatEdges(const MeshData3D& mesh, float edgeAngle);
    [[nodiscard]] static std::array<std::uint32_t, 3> getCornerBits(const std::array<std::size_t, 3>& order, std::uint8_t flatSides) noexcept;
    [[nodiscard]] static std::uint64_t getCornerKey(std::uint32_t vertex, std::uint32_t bits) noexcept;
    static void checkLightmap(int width, int height, std::span<const float> texels);
    static void checkLightmap(const MeshData3D& mesh, const Lightmap& lightmap);
    [[nodiscard]] static MeshData3D poseVertices(const MeshData3D& mesh, std::span<const float> morphWeights, const animation3d::SkinWeights3D* skin, std::span<const math::Mat4> palette);
    static void refreshNormals(MeshData3D& mesh, bool tangents);
    [[nodiscard]] static MeshData3D subdivideOnce(const MeshData3D& mesh, Subdivision scheme);
    [[nodiscard]] static bool attributesMatch(const MeshData3D& mesh, std::uint32_t lhs, std::uint32_t rhs, float tolerance) noexcept;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::MeshTools3D::Subdivision> : EnumTable<haylen::graphics3d::MeshTools3D::Subdivision> {
    static constexpr std::array<Entry, 2> kNames{{{"loop", Value::Loop}, {"catmullClark", Value::CatmullClark}}};
};

template <> struct EnumNames<haylen::graphics3d::MeshTools3D::Brush> : EnumTable<haylen::graphics3d::MeshTools3D::Brush> {
    static constexpr std::array<Entry, 5> kNames{{{"pull", Value::Pull}, {"smooth", Value::Smooth}, {"flatten", Value::Flatten}, {"inflate", Value::Inflate}, {"pinch", Value::Pinch}}};
};

} // namespace haylen::core
