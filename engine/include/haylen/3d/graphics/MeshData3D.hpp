#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/procedural/Geometry3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The vertices and triangles of a mesh on the CPU, in meters, which a `Mesh3D` takes to the GPU. Each attribute of the vertices lives in an array of its own, as many values as positions, and an attribute without values is one the mesh does not have. The triangles take the indices three by three, or the vertices in order when the mesh has no indices, with front faces that run counter-clockwise. Submeshes split the triangles into ranges, each drawn with the material of its slot, and the levels of detail after the first hold submeshes of their own over the same indices. The fields take any value, and `validate` checks them with a sentence for what is wrong.
class MeshData3D final {
  public:
    // The attributes of a vertex: its position, normal and tangent, whose `w` is the handedness of the bitangent, two sets of texture coordinates, a linear color, the four joints and weights of a skin, and the barycentric coordinates of the corners of the triangles, which wireframes read.
    enum class Semantic : std::uint8_t {
        Position,
        Normal,
        Tangent,
        Uv0,
        Uv1,
        Color,
        Joints,
        Weights,
        Barycentric,
    };

    // How the bytes of vertices hold the values of an attribute, each a size that the GPU reads. `Full` keeps them as the mesh does, floats of 32 bits and joints of 16 bits. `Half` holds floats of 16 bits, for positions, texture coordinates and colors. `Short` and `Byte` hold integers of 16 and 8 bits that stand for -1 to 1 in normals and tangents and for 0 to 1 in texture coordinates, colors and weights, where joints of `Byte` count up to 255. `Packed` holds a normal or a tangent in 10 bits for each axis and 2 bits for the handedness, from 0 for -1 to the most for 1. `Octahedral` folds a normal onto an octahedron, two integers of 16 bits.
    enum class Format : std::uint8_t {
        Full,
        Half,
        Short,
        Byte,
        Packed,
        Octahedral,
    };

    // The indices of a range of triangles and the material slot that draws them.
    struct Submesh {
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
        std::uint32_t material = 0;

        friend bool operator==(const Submesh&, const Submesh&) = default;
    };

    // The offsets that a morph target adds to the positions, normals and tangents of every vertex at its full weight, where an empty array moves nothing.
    struct MorphTarget {
        std::string name{};
        std::vector<math::Vec3> positions{};
        std::vector<math::Vec3> normals{};
        std::vector<math::Vec3> tangents{};
    };

    // A simpler level of the mesh, which draws while the mesh covers less than its share of the narrower side of the view, with submeshes over the indices of the mesh. The last level may have no submeshes, so the mesh draws nothing and casts no shadow while it covers less than its share, and a last level with a share of 0 never takes the place of the level before it. A level that knows its error, how far its surface lies from that of the mesh as a share of the diameter of the sphere of the mesh, draws by the pixels of the view instead, as `Quality3D::Levels` describes, and its `screenSize` serves only the programs that read no errors.
    struct Lod {
        float screenSize = 0.5F;
        std::vector<Submesh> submeshes{};
        float error = 0.0F;

        // The triangles of the level before it, which a mesh that streams its levels has not loaded yet, or 0 to count those of the submeshes.
        std::uint32_t trianglesBefore = 0;
    };

    // How a height image moves the vertices: the distance in meters that white moves a vertex along its normal, the height that leaves a vertex in place, from 0 to 1, and the set of texture coordinates that reads the image.
    struct Displacement {
        float scale = 0.1F;
        float midlevel = 0.0F;
        int texCoord = 0;
    };

    // Where one attribute lies in each vertex of interleaved bytes, at its offset in bytes from the start of the vertex, and the format of its values.
    struct VertexStream {
        Semantic semantic = Semantic::Position;
        std::size_t offset = 0;
        Format format = Format::Full;
    };

    std::vector<math::Vec3> positions{};
    std::vector<math::Vec3> normals{};
    std::vector<math::Vec4> tangents{};
    std::vector<math::Vec2> uv0{};
    std::vector<math::Vec2> uv1{};
    std::vector<math::Color> colors{};
    std::vector<std::array<std::uint16_t, 4>> joints{};
    std::vector<math::Vec4> weights{};

    // How far each vertex lies from the three edges of its triangles, from 0 on an edge to 1 at the corner across from it, or 1 at every corner of a triangle for an edge that no wireframe draws, which `MeshTools3D::addBarycentrics` gives.
    std::vector<math::Vec3> barycentrics{};
    std::vector<std::uint32_t> indices{};
    std::vector<Submesh> submeshes{};
    std::vector<MorphTarget> morphTargets{};
    std::vector<Lod> lods{};

    // The box and the sphere around every position, which `recomputeBounds` computes.
    math::Box3D box{};
    math::Sphere3D sphere{};

    // Takes the vertices and triangles that a generator of 3D built, a submesh for each of its groups, with their bounds.
    [[nodiscard]] static MeshData3D fromGeometry(procedural3d::Geometry3D geometry);

    // The format of the vertex buffers of the GPU that reads an attribute in a format, such as the program of a renderer of a plugin that draws the bytes that `MeshTools3D::interleave` returns. Throws `std::invalid_argument` with the formats that the attribute takes for another one.
    [[nodiscard]] static gpu::Device::VertexFormat getVertexFormat(Semantic semantic, Format format = Format::Full);

    // The bytes that one value of an attribute takes in a format. Throws `std::invalid_argument` as `getVertexFormat` does.
    [[nodiscard]] static std::size_t getValueSize(Semantic semantic, Format format = Format::Full);

    [[nodiscard]] std::size_t getVertexCount() const noexcept {
        return positions.size();
    }

    // The count of the indices that the triangles take, the vertices in order when the mesh has no indices.
    [[nodiscard]] std::size_t getIndexCount() const noexcept {
        return indices.empty() ? positions.size() : indices.size();
    }

    // The vertex at a corner of the triangles, by the place of the corner among the indices.
    [[nodiscard]] std::uint32_t getCorner(std::size_t corner) const noexcept {
        return indices.empty() ? static_cast<std::uint32_t>(corner) : indices[corner];
    }

    [[nodiscard]] bool has(Semantic semantic) const noexcept;

    // How many values an attribute holds, which `validate` compares with the count of the vertices.
    [[nodiscard]] std::size_t getCount(Semantic semantic) const noexcept;

    // How many numbers a value of an attribute holds, from 2 for texture coordinates to 4.
    [[nodiscard]] static std::size_t getComponentCount(Semantic semantic) noexcept;

    // The value of an attribute of a vertex as four numbers, of which the attribute takes as many as it has. The vertex and the attribute exist in the mesh.
    [[nodiscard]] std::array<float, 4> getValue(Semantic semantic, std::size_t vertex) const noexcept;
    void setValue(Semantic semantic, std::size_t vertex, const std::array<float, 4>& value) noexcept;

    // Replaces the values of an attribute with numbers that hold the numbers of each vertex one after another, and none take the attribute out. Throws `std::invalid_argument` for numbers that hold no whole values.
    void setValues(Semantic semantic, std::span<const float> numbers);

    // The submeshes of the first level, one over every index when the mesh names none.
    [[nodiscard]] std::vector<Submesh> getSubmeshes() const;

    // Reads the attributes of the streams from interleaved bytes of vertices that lie `stride` bytes apart, as many vertices as the bytes hold, replacing the values that the mesh held for them. Throws `std::invalid_argument` for a stream that reaches past the stride, a format that its attribute does not take or bytes that hold no whole vertices.
    void readVertices(std::span<const std::byte> bytes, std::size_t stride, std::span<const VertexStream> streams);

    // Reads the indices from bytes of integers of 16 or 32 bits, which count the vertices from 0. Throws `std::invalid_argument` for bytes that hold no whole indices.
    void readIndices(std::span<const std::byte> bytes, gpu::Device::IndexType type);

    // Throws `std::invalid_argument` with a sentence for a mesh without positions, an attribute or a morph target of another count than the positions, a value that is not finite, triangles that are not whole, an index past the last vertex, a submesh past the indices, joints without weights or levels of detail out of order.
    void validate() const;

    // Throws `std::invalid_argument` as `validate` does for the attributes of the vertices alone: no positions, an attribute of another count than the positions, joints without weights or a value that is not finite. The triangles, the submeshes and the levels of detail stay unchecked, as an update of a range of vertices needs.
    void validateVertices() const;

    // Takes out the triangles that repeat a vertex or whose corners lie on one line, keeping the order of the others, and moves the ranges of the submeshes and the levels with them. A mesh that loses its last triangle becomes an empty one, without vertices. Returns how many it took out.
    std::size_t removeDegenerateTriangles();

    // Gives each corner of the triangles the normal of the faces around its position whose normals lie within the smoothing angle of its own face, each weighted by the angle of its corner there, so edges sharper than the angle stay sharp. A vertex whose corners take different normals splits: it keeps its number with the first of them, and a new vertex after the others takes each other normal. Returns the vertex that each vertex came from, its own number for those that the mesh had, so what a caller keeps for each vertex follows the new ones. The tangents go, since they follow the normals. Throws `std::invalid_argument` as `validate` does, and for an angle outside 0 to pi.
    std::vector<std::uint32_t> generateNormals(float smoothingAngle);

    // Moves each vertex along its normal by the red of the height image at its texture coordinates, read between the four nearest pixels and repeated past the edges, so the relief changes the shape of the mesh, its depth and its shadows, as a terrain from a height map or the stones of a wall do. The vertices at one position move together, along the mean of their normals and by the mean of their heights, so the edges that split vertices by their normals or texture coordinates stay closed. The normals and tangents go, since the faces turn, so a mesh that draws lit takes `generateNormals` after it, and the bounds follow. Throws `std::invalid_argument` as `validate` does, for a mesh without normals or the set of texture coordinates, an empty image, a scale or a midlevel that is not finite, or a set other than 0 and 1.
    void displace(const graphics::Image& heights, const Displacement& options);

    // Computes the tangents of the vertices in the MikkTSpace convention from the positions, the normals and the first texture coordinates, the convention that normal maps are baked in, splitting a vertex whose corners take different tangents and returning the vertex that each vertex came from as `generateNormals` does. The bitangent runs up the image, against the second coordinate, as the normal textures of glTF take it, so a mapping that is not mirrored takes a handedness of 1. Throws `std::invalid_argument` as `validate` does, and for a mesh without normals or first texture coordinates.
    std::vector<std::uint32_t> generateTangents();

    // The normals that the contour of a material moves the vertices out along: for each vertex the mean of the faces around its position, each weighted by the angle of its corner there, so the vertices that share a position move together and a hard edge opens no gap. A mesh whose vertices share their normals wherever they share a position needs none, so it returns no normals for it.
    [[nodiscard]] std::vector<math::Vec3> makeContourNormals() const;

    void recomputeBounds();

    // Returns the box around the points and the sphere around them from the middle of the box. Throws `std::invalid_argument` for no points.
    [[nodiscard]] static std::pair<math::Box3D, math::Sphere3D> computeBounds(std::span<const math::Vec3> points);

  private:
    // The vertex format of each attribute, in the order of `Semantic`, in each format, in the order of `Format`.
    static constexpr std::array<std::array<std::optional<gpu::Device::VertexFormat>, 6>, 9> kVertexFormats{{
        {gpu::Device::VertexFormat::Float3, gpu::Device::VertexFormat::Half4},
        {gpu::Device::VertexFormat::Float3, std::nullopt, gpu::Device::VertexFormat::Short4Normalized, gpu::Device::VertexFormat::Byte4Normalized, gpu::Device::VertexFormat::UInt1010102Normalized, gpu::Device::VertexFormat::Short2Normalized},
        {gpu::Device::VertexFormat::Float4, std::nullopt, gpu::Device::VertexFormat::Short4Normalized, gpu::Device::VertexFormat::Byte4Normalized, gpu::Device::VertexFormat::UInt1010102Normalized},
        {gpu::Device::VertexFormat::Float2, gpu::Device::VertexFormat::Half2, gpu::Device::VertexFormat::UShort2Normalized},
        {gpu::Device::VertexFormat::Float2, gpu::Device::VertexFormat::Half2, gpu::Device::VertexFormat::UShort2Normalized},
        {gpu::Device::VertexFormat::Float4, gpu::Device::VertexFormat::Half4, gpu::Device::VertexFormat::UShort4Normalized, gpu::Device::VertexFormat::UByte4Normalized},
        {gpu::Device::VertexFormat::UShort4, std::nullopt, std::nullopt, gpu::Device::VertexFormat::UByte4},
        {gpu::Device::VertexFormat::Float4, std::nullopt, gpu::Device::VertexFormat::UShort4Normalized, gpu::Device::VertexFormat::UByte4Normalized},
        {gpu::Device::VertexFormat::Float3, std::nullopt, gpu::Device::VertexFormat::UShort4Normalized, gpu::Device::VertexFormat::UByte4Normalized},
    }};

    // The sum of the normals and heights of the vertices at one position, which a displacement moves together.
    struct DisplacedPosition {
        math::Vec3 normal;
        float height = 0.0F;
        int count = 0;
    };

    // The value of one attribute at each corner of the triangles.
    struct CornerValue {
        std::uint32_t vertex = 0;
        math::Vec4 value{};
    };

    // The first vertex at the position of each vertex.
    [[nodiscard]] std::vector<std::uint32_t> findFirstVertices() const;
    [[nodiscard]] static float readHeight(const graphics::Image& heights, math::Vec2 coordinates) noexcept;
    [[nodiscard]] static int wrapPixel(float value, int size) noexcept;
    void resizeAttribute(Semantic semantic, std::size_t count);
    void checkFinite() const;
    void checkSubmeshes(std::span<const Submesh> ranges, std::string_view owner) const;

    // Gives each corner its value of an attribute, which goes into the normals, or into the tangents for `tangentsOnly`. The first value of a vertex takes its place, each other one takes a new vertex after the others, which the corners of the vertex with the same value share, and a vertex without corners stays as it is. Returns the vertex that each vertex came from.
    std::vector<std::uint32_t> splitCorners(std::span<const CornerValue> corners, bool tangentsOnly);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::MeshData3D::Semantic> : EnumTable<haylen::graphics3d::MeshData3D::Semantic> {
    static constexpr std::array<Entry, 9> kNames{{{"position", Value::Position}, {"normal", Value::Normal}, {"tangent", Value::Tangent}, {"uv0", Value::Uv0}, {"uv1", Value::Uv1}, {"color", Value::Color}, {"joints", Value::Joints}, {"weights", Value::Weights}, {"barycentric", Value::Barycentric}}};
};

template <> struct EnumNames<haylen::graphics3d::MeshData3D::Format> : EnumTable<haylen::graphics3d::MeshData3D::Format> {
    static constexpr std::array<Entry, 6> kNames{{{"full", Value::Full}, {"half", Value::Half}, {"short", Value::Short}, {"byte", Value::Byte}, {"packed", Value::Packed}, {"octahedral", Value::Octahedral}}};
};

} // namespace haylen::core
