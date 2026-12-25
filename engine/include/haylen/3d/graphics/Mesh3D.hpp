#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/animation/SkinWeights3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/TexturePatch3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation3d {
class MorphTargets3D;
} // namespace haylen::animation3d

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class MeshPool3D;
class MeshStream3D;
class StreamedMesh3D;

// Shared handle to a mesh on the GPU: the vertex buffers of the attributes that the programs of the renderer read, the index buffer, the submeshes and levels of detail and the bounds of its vertices. An immutable mesh keeps what it was made with, and a dynamic one takes new vertices and indices for ranges of them. A skinned mesh, whose joints bend its vertices by the palette of each instance, and a mesh with morph targets, which move its vertices by the weights of each instance, keep their skin and targets in a deformation image that the vertex stages read, so the GPU deforms them. The buffers go back to the GPU device after the last handle goes away.
class Mesh3D final {
  public:
    // How the vertex buffers hold the attributes: all of them interleaved in one buffer, or the positions in a buffer of their own and the other attributes interleaved in a second one, which a pass that reads only positions, such as a pass of depth or shadows, reads alone.
    enum class Layout : std::uint8_t {
        Interleaved,
        SeparatePositions,
    };

    // A pickable mesh keeps its positions, normals, first texture coordinates, indices, skin and morph targets on the CPU with a tree of the triangles of its first level, which picking casts rays against, and a dynamic one builds the tree again at the first pick after an update. The skin weights, of 4 or 8 influences, and the morph targets, which the mesh reads while it is made and does not keep, give the vertices of a mesh whose data holds no joints and no morph targets of its own a skin and targets that the GPU applies, for as many vertices as the data.
    struct Options {
        bool dynamic = false;
        bool pickable = false;

        // Whether compute programs write the vertices of a dynamic mesh, whose vertex buffers then also serve as storage buffers that code reads back. `markWritten` tells that a dispatch of the frame writes them. The CPU never sees those vertices, so such a mesh takes its bounds from `bounds`.
        bool written = false;

        // Whether a dynamic mesh tells the views how far each update moves its vertices, so the effects that follow the motion of their surfaces, such as temporal antialiasing and motion blur, follow a mesh that bends as they follow one that travels. Every `updateVertices` notes the way of its vertices by itself, and the dispatch of a mesh of the option `written` writes it into the image of `beginMotion`. The notes cost nothing until a view follows the motion of the mesh.
        bool motion = false;

        // The box around the vertices in place of the one of the data, as `setBounds` gives it later.
        std::optional<math::Box3D> bounds{};

        // Whether the mesh keeps its data on the CPU, which costs about as much memory as it takes on the GPU, for code that reads the mesh later, such as an export of it to a file. An update of a dynamic mesh changes that data too.
        bool keepData = false;

        // Whether the mesh keeps the shadow volume that the lights whose shadow method is `Volume` extrude from it, built from its first level of detail, which a closed mesh that neither bends nor changes holds.
        bool shadowVolume = false;

        // Whether the mesh keeps the normals of `MeshData3D::makeContourNormals` where its hard edges need them, in a vertex buffer that only the contours of materials read, and those normals when the caller made them ahead, such as on the task pool. A dynamic mesh keeps none, since its contours follow the normals that its updates bring.
        bool contour = true;
        const std::vector<math::Vec3>* contourNormals = nullptr;
        Layout layout = Layout::Interleaved;
        const animation3d::SkinWeights3D* skinWeights = nullptr;
        const animation3d::MorphTargets3D* morphTargets = nullptr;

        // The size of the indices on the GPU, 16 bits when every vertex fits in them and 32 bits otherwise when the options name none.
        std::optional<gpu::Device::IndexType> indexType{};

        // The pool whose buffers hold the vertices and the indices of the mesh, with the layout of the pool, 32 bits for each index and the attributes of the pool and no other. A mesh with a skin or morph targets takes no pool, since the GPU finds the ones of a vertex by its place in the buffers of the mesh.
        const MeshPool3D* pool = nullptr;

        // Whether the mesh comes back by itself once another GPU device replaced a lost one, from a compressed copy of its bytes. A mesh whose owner makes it again from its file, which `takeContent` brings back, keeps none, while a dynamic mesh always comes back from the bytes that its updates change.
        bool keepContent = true;
        std::string_view label{};
    };

    // The shadow volume of a mesh: a vertex buffer of the position and the normal of the triangle of each vertex, three floats each, and an index buffer of 32 bits with the caps and the sides of the volume.
    struct ShadowVolume {
        graphics::Buffer vertices;
        graphics::Buffer indices;
        std::uint32_t indexCount = 0;
    };

    // What a mesh made with the option `keepData` keeps: its vertices, triangles, submeshes, levels of detail and morph targets, with the morph targets of its options among them, and the skin weights of its options.
    struct KeptData {
        MeshData3D data{};
        std::optional<animation3d::SkinWeights3D> skinWeights{};
    };

    // The bytes of a vertex of a shadow volume.
    static constexpr int kShadowVolumeStride = 24;

    // The format and the bytes of a normal of the buffer of `getContourNormals`.
    static constexpr gpu::Device::VertexFormat kContourNormalFormat = gpu::Device::VertexFormat::Short4Normalized;
    static constexpr int kContourNormalStride = 8;

    // The format and the bytes of the coordinates of a vertex in the buffer of `getBarycentrics`.
    static constexpr gpu::Device::VertexFormat kBarycentricFormat = gpu::Device::VertexFormat::UByte4Normalized;
    static constexpr int kBarycentricStride = 4;

    // Where an attribute lies in the vertex buffers, in the format the programs read.
    struct Attribute {
        MeshData3D::Semantic semantic = MeshData3D::Semantic::Position;
        int buffer = 0;
        int offset = 0;
        gpu::Device::VertexFormat format = gpu::Device::VertexFormat::Float3;
    };

    // The indices that a draw of the mesh takes, of every submesh, in place of all of them.
    struct DrawRange {
        std::uint32_t firstIndex = 0;
        std::uint32_t indexCount = 0;
    };

    // Where a ray meets a pickable mesh: the submesh and the triangle of the indices, the point, the normal of the face that the ray hits, which faces the ray, the normal of the vertices there and the first texture coordinates there, both 0 for a mesh without them, whether the ray hits the front, and the distance along the ray.
    struct Hit {
        std::uint32_t submesh = 0;
        std::uint32_t triangle = 0;
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 smoothNormal{};
        math::Vec2 uv{};
        bool front = true;
        float distance = 0.0F;
    };

    // How an instance bends a skinned or morphed mesh: the palette of its joints, 12 floats for each joint of the mesh that hold the first three rows of its matrix, one weight for each morph target, and whether the skin bends by dual quaternions. Each list is empty for a mesh without a skin or without targets.
    struct Pose {
        std::span<const float> palette{};
        std::span<const float> morphWeights{};
        bool dualQuaternions = false;
    };

    // The skin and the morph targets of the mesh in its deformation image: the joints of its skin and the influences of each vertex, 4 or 8, both 0 without a skin, the count of its morph targets, the first texel of the range of the entries of each vertex and of the entries, the texels of one entry, the first texel of the positions of the vertices as the mesh was made, which the image holds only on a device that bends them in compute programs and 0 elsewhere, whether the entries move normals and tangents, and whether the image holds how far the vertices moved since the frame before as the entries of one target that no count names. The first two texels of the image are its header, which holds the influences, the first texels of the ranges and of the entries, the attributes that an entry moves and the first texel of the positions, and the skin starts after it, as `haylen/3d/deform3d.glsl` reads them.
    struct Deformation {
        std::uint32_t jointCount = 0;
        std::uint32_t influenceCount = 0;
        std::uint32_t morphTargetCount = 0;
        int rangesTexel = 0;
        int entriesTexel = 0;
        int entryTexels = 0;
        int positionsTexel = 0;
        bool morphsNormals = false;
        bool morphsTangents = false;
        bool keepsMotion = false;
    };

    // A sphere around the vertices that a joint of the skin moves, in the space of the mesh before the skin bends it, which the bounds of a posed instance follow.
    struct JointBounds {
        std::uint32_t joint = 0;
        math::Sphere3D sphere{};
    };

    // The texels in a row of a deformation image of 3D, each four floats, and the texels of the header of the deformation image of a mesh.
    static constexpr int kDeformationWidth = 1024;
    static constexpr int kDeformationHeader = 2;

    // The most vertices that indices of 16 bits reach.
    static constexpr std::size_t kNarrowVertices = 65536;

    // The attributes that reach the GPU, in the order of the buffers.
    static constexpr std::array<MeshData3D::Semantic, 6> kAttributes{MeshData3D::Semantic::Position, MeshData3D::Semantic::Normal, MeshData3D::Semantic::Tangent, MeshData3D::Semantic::Uv0, MeshData3D::Semantic::Uv1, MeshData3D::Semantic::Color};

    Mesh3D() = default;

    static void describe(core::TypeBuilder<Mesh3D>& type);

    // Validates the data and makes its buffers on the device, with the bounds of the data. The joints and weights of the data become a skin of 4 influences with weights that add up to one, and its morph targets keep the vertices they move. Throws `std::invalid_argument` as `MeshData3D::validate` does, for indices of 16 bits with more vertices than they reach, for skin weights or morph targets in the options of another count of vertices than the data or of data that holds its own, for joints whose weights add up to 0, for a mesh of a pool whose data holds other attributes than the pool, a skin or morph targets or whose options ask for indices of 16 bits, and for a shadow volume of a dynamic, skinned or morphed mesh or of a mesh that is not closed, whose edges must each join two triangles that run along it in opposite ways. Throws `std::runtime_error` for a skin or morph targets on a device that samples no images of four floats, or larger than its images hold.
    [[nodiscard]] static Mesh3D create(graphics::Device& device, const MeshData3D& data, const Options& options);
    [[nodiscard]] static Mesh3D create(graphics::Device& device, const MeshData3D& data);

    // Throws `std::invalid_argument` for skin weights or morph targets, each of which may be missing, of another count of vertices than the mesh, as `create` does.
    static void checkDeformation(std::size_t vertexCount, const animation3d::SkinWeights3D* skinWeights, const animation3d::MorphTargets3D* morphTargets);

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }
    [[nodiscard]] bool isDynamic() const noexcept;
    [[nodiscard]] bool isPickable() const noexcept;

    // Whether compute programs write the vertices of the mesh.
    [[nodiscard]] bool isWritten() const noexcept;

    // The arguments that the renderer draws a mesh of the option `written` with, one record of five words for an indirect draw of indices, whose first word counts the indices and whose others stay as they are. A compute program that fills a part of the mesh writes that word, so the GPU draws as many triangles as it wrote and the CPU never reads the count. The word holds every index of the mesh when it is made and once a lost GPU device was replaced. The buffer is invalid for another mesh and for one with levels of detail or several submeshes. A draw of several copies, a view of both eyes, a mesh with a draw range and a device without `indirectBuffers` take every triangle of the mesh instead, so the program gives the triangles past its count one place for their corners.
    [[nodiscard]] const graphics::Buffer& getDrawArguments() const noexcept;

    [[nodiscard]] bool hasKeptData() const noexcept;

    // The data of a mesh made with the option `keepData`, which any thread may read, or null. It stays as it is when an update changes the mesh, which then keeps new data.
    [[nodiscard]] std::shared_ptr<const KeptData> getKeptData() const noexcept;

    // The shadow volume of a mesh made with the option `shadowVolume`, or nothing.
    [[nodiscard]] const std::optional<ShadowVolume>& getShadowVolume() const noexcept;

    // The normals that a contour of the mesh moves its vertices out along, one for each vertex, or an invalid buffer for a mesh whose contours follow its own normals.
    [[nodiscard]] const graphics::Buffer& getContourNormals() const noexcept;

    // The barycentric coordinates of the data, one for each vertex, in a vertex buffer that only the wireframes of materials and the shaders that read them take, or an invalid buffer for a mesh without them.
    [[nodiscard]] const graphics::Buffer& getBarycentrics() const noexcept;

    // Casts the ray, in the space of the mesh, against the triangles of its first level, as the mesh was made or bent by a pose as the GPU bends them, and returns the nearest hit. The rays that meet one pose in turn, such as those of the copies of a batch, bend the vertices once. Throws `std::logic_error` for a mesh that is not pickable, and `std::invalid_argument` for a pose of another count of joints or morph targets than the mesh.
    [[nodiscard]] std::optional<Hit> raycast(const math::Ray3D& ray) const;
    [[nodiscard]] std::optional<Hit> raycast(const math::Ray3D& ray, const Pose& pose) const;

    // Fills `hits` with every triangle of the first level that the ray meets, from the start of the ray, as `raycast` meets the nearest. Throws as `raycast` does.
    void raycastAll(const math::Ray3D& ray, std::vector<Hit>& hits) const;
    void raycastAll(const math::Ray3D& ray, const Pose& pose, std::vector<Hit>& hits) const;

    // Whether a frustum of the world reaches a triangle of the first level of the mesh, bent by the pose and placed by the matrix, or holds every one of them for a whole mesh. Throws as `raycast` does.
    [[nodiscard]] bool isReached(const math::Frustum3D& frustum, const math::Mat4& transform, const Pose& pose, bool whole) const;

    // A number that no other mesh of the process takes, which sorts the draws of one mesh together.
    [[nodiscard]] std::uint32_t getId() const noexcept;

    // A number that grows with every change of the vertices, the indices or the draw range, which tells a renderer that keeps what a mesh drew, such as a shadow, to draw it again.
    [[nodiscard]] std::uint32_t getVersion() const noexcept;
    [[nodiscard]] Layout getLayout() const noexcept;
    [[nodiscard]] std::uint32_t getVertexCount() const noexcept;
    [[nodiscard]] std::uint32_t getIndexCount() const noexcept;
    [[nodiscard]] gpu::Device::IndexType getIndexType() const noexcept;
    [[nodiscard]] bool has(MeshData3D::Semantic semantic) const noexcept;
    [[nodiscard]] std::span<const Attribute> getAttributes() const noexcept;

    // The vertex buffers with the bytes from one vertex to the next in each, and the index buffer.
    [[nodiscard]] std::span<const graphics::Buffer> getVertexBuffers() const noexcept;
    [[nodiscard]] std::span<const int> getStrides() const noexcept;
    [[nodiscard]] const graphics::Buffer& getIndexBuffer() const noexcept;

    // The bytes of the vertices of a dynamic mesh in one of its vertex buffers as the GPU holds them, or nothing for another mesh and for one whose vertices compute programs write, whose buffers `graphics::Device::readBuffer` reads back.
    [[nodiscard]] std::span<const std::byte> getVertexBytes(std::size_t buffer) const noexcept;

    // The bytes of the indices of a dynamic mesh as the GPU holds them, up to a whole word, or nothing for another mesh.
    [[nodiscard]] std::span<const std::byte> getIndexBytes() const noexcept;

    // The first index of the mesh in its index buffer, which the submeshes and the draw range count from, and its first vertex in its vertex buffers, which its indices already count in, both 0 for a mesh without a pool, and the number of its pool, which no other pool of the process takes, or 0 without one.
    [[nodiscard]] std::uint32_t getFirstIndex() const noexcept;
    [[nodiscard]] std::uint32_t getFirstVertex() const noexcept;
    [[nodiscard]] std::uint32_t getPoolId() const noexcept;

    // The pool of the mesh, or a handle to no pool.
    [[nodiscard]] MeshPool3D getPool() const noexcept;

    [[nodiscard]] std::span<const MeshData3D::Submesh> getSubmeshes() const noexcept;
    [[nodiscard]] std::span<const MeshData3D::Lod> getLods() const noexcept;

    // The submeshes of a level of detail, 0 for the first and the levels after it in the order of `getLods`, or the last level for a level past it.
    [[nodiscard]] std::span<const MeshData3D::Submesh> getSubmeshes(std::size_t level) const noexcept;

    // Whether the mesh streams its levels of detail, as a mesh with levels of a model loaded with the option `stream` does, and the finest level that the GPU holds, 0 for the finest of the mesh. The levels finer than that one draw what it draws, so every pass, shadow and capture shows one level, and the bounds hold every level from the start.
    [[nodiscard]] bool isStreamed() const noexcept;
    [[nodiscard]] std::uint32_t getLoadedLevel() const noexcept;

    // Asks for a level of a streamed mesh, which arrives in a later frame while the budget of `graphics::Device::setStreamingBudget` has room for it. The renderer asks for the level of every instance that a view shows, the finest that a frame asks for counts, and a mesh that nothing asks for keeps its levels until others need their memory. A mesh that does not stream takes nothing. Several threads may ask at once.
    void requestLevel(std::uint32_t level) const noexcept;
    [[nodiscard]] const math::Box3D& getBox() const noexcept;
    [[nodiscard]] const math::Sphere3D& getSphere() const noexcept;

    // How many meters one repeat of a set of texture coordinates, 0 or 1, covers on the triangles of a material slot, within which nine tenths of their area stay as the mesh was made. The size tells how many pixels of the screen a texture covers, such as for `graphics::Device::requestLevels`. It is infinite where the triangles show one point of a texture, for a slot or a set that the mesh lacks and for a dynamic mesh, whose vertices change.
    [[nodiscard]] float getRepeatSize(std::uint32_t material, int set) const noexcept;

    // The runs of triangles of a material slot of the first level, with their places in the space of the mesh as it was made and in its texture coordinates, or none for a slot or texture coordinates that the mesh lacks and for a dynamic mesh.
    [[nodiscard]] std::span<const TexturePatch3D> getTexturePatches(std::uint32_t material) const noexcept;

    [[nodiscard]] bool isSkinned() const noexcept;
    [[nodiscard]] bool hasMorphTargets() const noexcept;
    [[nodiscard]] const Deformation& getDeformation() const noexcept;

    // The spheres of the joints that move vertices, in the order of the joints, and the farthest that each morph target moves a vertex at a weight of one. The spheres of a mesh that streams hold every level that it has held, so they grow as finer levels arrive and never shrink.
    [[nodiscard]] std::span<const JointBounds> getJointBounds() const noexcept;
    [[nodiscard]] std::span<const float> getMorphReaches() const noexcept;

    // The image of floats, `kDeformationWidth` texels wide, that holds the skin and the morph targets, or the motion of a mesh made with the option `motion` once a view followed it, or no image for another mesh.
    [[nodiscard]] gpu::Device::Image getDeformationImage() const noexcept;

    // Gives the bounds of the vertices, such as after an update moved them out of the bounds the mesh was made with. The instances of the mesh take them when the next frame draws their world.
    void setBounds(const math::Box3D& box);

    [[nodiscard]] const std::optional<DrawRange>& getDrawRange() const noexcept;

    // Throws `std::invalid_argument` for a range past the indices or of triangles that are not whole, and `std::logic_error` for a mesh that streams its levels, whose indices come and go.
    void setDrawRange(const std::optional<DrawRange>& value);

    // Writes the attributes of the vertices of the data from the vertex at `firstVertex`, before the passes of the frame. The data holds the attributes of the mesh, for as many vertices as its positions, and the barycentric coordinates of a mesh with some stay as they are for data without them. Throws `std::logic_error` for a mesh that is not dynamic and `std::invalid_argument` for data with other attributes, values that are not finite or vertices past the end of the mesh.
    void updateVertices(graphics::Device& device, const MeshData3D& data, std::uint32_t firstVertex);

    // Writes indices from the index at `firstIndex`, before the passes of the frame. Throws `std::logic_error` for a mesh that is not dynamic and `std::invalid_argument` for indices past the end of the mesh or that name a vertex past its last one.
    void updateIndices(graphics::Device& device, std::span<const std::uint32_t> values, std::uint32_t firstIndex);

    // Tells that a dispatch of the frame writes the vertices of a mesh made with the option `written`, so the shadows and the views that keep what the mesh drew draw it again. Throws `std::logic_error` for another mesh.
    void markWritten();

    // The storage image that a dispatch of this frame writes the motion of the vertices into with `haylen/3d/motion3d.glsl`, or an invalid texture while no view follows the motion of the mesh, which spares the dispatch the work. Throws `std::logic_error` for a mesh made without the options `written` and `motion`.
    [[nodiscard]] graphics::Texture beginMotion(graphics::Device& device);

    // Forgets how far the vertices moved in this frame, as a mesh that jumps to another shape needs, so no view takes the jump for motion. It does nothing for a mesh made without the option `motion`.
    void clearMotion();

    // Whether an update of this frame noted how far the vertices of the mesh moved.
    [[nodiscard]] bool hasMotion() const noexcept;

    // The renderer tells as a frame ends whether a view followed the motion of the mesh in it, which the updates of the next frame note then.
    void followMotion(bool follows) const noexcept;

    // Takes the bytes on the GPU of a mesh that was made again from the same data, which every handle of this one then draws. Neither of them lies in a pool.
    void takeContent(const Mesh3D& made) const;

    [[nodiscard]] bool operator==(const Mesh3D& other) const noexcept {
        return state == other.state;
    }

  private:
    friend class RenderWorld3D;
    friend class StreamedMesh3D;
    struct State;

    explicit Mesh3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void checkPool(const MeshPool3D& pool, const MeshData3D& data, const Options& options);
    static void checkWritten(graphics::Device& device, const Options& options);
    static void checkMotion(graphics::Device& device, std::size_t vertices, const Options& options);
    [[nodiscard]] static std::pair<math::Box3D, math::Sphere3D> measureBox(const math::Box3D& box);
    void makeDrawArguments(graphics::Device& device, const Options& options) const;
    void makeBuffers(graphics::Device& device, std::span<const std::vector<std::byte>> vertices, std::span<const std::byte> indices, const Options& options) const;

    // Writes the values of the attributes of every vertex of the data into the bytes of each vertex buffer, from the first vertex on, laid out as the mesh lays them.
    void packVertices(const MeshData3D& data, std::span<std::vector<std::byte>> buffers, std::uint32_t firstVertex) const;

    // Keeps the bytes that bring back a mesh that changes or lies in a pool, whose buffers keep no copy.
    void holdContent(graphics::Device& device, std::vector<std::vector<std::byte>> vertices, std::vector<std::byte> indices, const Options& options) const;
    [[nodiscard]] std::vector<std::byte> packIndices(std::span<const std::uint32_t> values) const;
    void writeIndices(std::span<const std::uint32_t> values, std::byte* target) const;
    [[nodiscard]] std::size_t getIndexSize() const noexcept;
    static void writeValue(const MeshData3D& data, MeshData3D::Semantic semantic, std::size_t vertex, std::byte* target);
    void checkUpdate(const char* what) const;
    void checkPickable() const;
    void checkPose(const Pose& pose) const;
    void keepData(const MeshData3D& data, const Options& options) const;

    // The data of a mesh that keeps it, for an update to change. What `getKeptData` handed out stays as it is.
    [[nodiscard]] KeptData& changeKeptData() const;
    void buildDeformation(graphics::Device& device, const MeshData3D& data, const Options& options) const;
    void buildContourNormals(graphics::Device& device, const MeshData3D& data, const Options& options) const;
    void buildBarycentrics(graphics::Device& device, const MeshData3D& data, const Options& options) const;
    void packBarycentrics(const MeshData3D& data, std::uint32_t firstVertex) const;
    void buildShadowVolume(graphics::Device& device, const MeshData3D& data, const Options& options) const;

    // Makes the mesh stream its levels from the stream while it holds the level, with the bounds of every level.
    void beginStreaming(const MeshStream3D& stream, std::uint32_t level) const;

    // Swaps the vertices, the indices, the skin, the targets and the ranges of the levels with those of another mesh of the same attributes, so every handle of the mesh draws them from the next frame on, from the level that they start at. The box and the sphere stay, and the spheres of the joints and the reaches of the targets grow to hold the vertices that arrive.
    void exchange(const Mesh3D& other, std::uint32_t level) const;
    void growJointBounds(std::span<const JointBounds> others) const;
    [[nodiscard]] static math::Sphere3D joinSpheres(const math::Sphere3D& first, const math::Sphere3D& second) noexcept;

    // How many times a level that arrived grew the spheres of the joints of any mesh, so a world places its posed instances again only once one did.
    [[nodiscard]] static std::uint32_t getJointBoundsChanges() noexcept;

    // How many times `setBounds` changed the bounds of any mesh, that count at the last change of this one, or 0 before its first, and how many meshes changed their bounds for the first time after an instance took them. A world follows the instances of the meshes that changed and looks for others only once the last count grew.
    [[nodiscard]] static std::uint64_t getBoundsChanges() noexcept;
    [[nodiscard]] std::uint64_t getBoundsChange() const noexcept;
    [[nodiscard]] static std::uint64_t getPlacedBoundsChanges() noexcept;
    void notePlaced() const noexcept;

    // Takes the finest level that the draws asked for since the last call, or none.
    [[nodiscard]] std::optional<std::uint32_t> takeRequest() const noexcept;
    [[nodiscard]] std::size_t countBytes() const noexcept;

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Mesh3D::Layout> : EnumTable<haylen::graphics3d::Mesh3D::Layout> {
    static constexpr std::array<Entry, 2> kNames{{{"interleaved", Value::Interleaved}, {"separatePositions", Value::SeparatePositions}}};
};

} // namespace haylen::core
