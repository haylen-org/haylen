#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/graphics/AppliedState3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RenderState3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

struct ViewState3D;

// A submesh of an instance that a view draws, with the key it sorts by, whose highest bits hold its queue, and the slot of the handle of its instance, which keeps its place in the order of draws of equal keys for as long as the instance lives. A draw of a run of instances that share the submesh, its level of detail, the mesh and the material draws every one of them, whose records lie one after another in the stream of instances of the view from the first. A draw of a pass of the views names the pass among those of its view counted from 1, and draws with the material of the pass.
struct DrawItem3D {
    // The queues of a view, drawn in this order: opaque surfaces, masked surfaces, the sky queue, which draws no surface of the world, blended surfaces and the surfaces of the overlay queue. The alpha mode of a material picks the first three, which also decide how the surface draws in the overlay queue.
    enum class Queue : std::uint8_t {
        Opaque,
        Mask,
        Blend,
        Overlay,
    };

    // What a draw shows of its material: its surface, its contour, the back faces of the mesh moved out along its normals, or its wireframe, the lines along the edges of the triangles. A cap draws in three steps, which come after one another: the faces of the body behind the plane count in the stencil where the body is solid at the plane, the face of the cap fills those pixels, and it draws once more without color to wipe what the other planes and the eyes that the cap does not face left of the count.
    enum class Part : std::uint8_t {
        Surface,
        Contour,
        Wireframe,
        CapMarks,
        CapFace,
        CapWipe,
    };

    // Some of the copies of a batch that a draw covers: the first of them among the records of the batch, or among the places of the stream for copies that lie apart in the records, with their count, 0 for every copy that draws mirrored or not as the draw does.
    struct CopyRange {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        bool listed = false;
        bool mirrored = false;

        [[nodiscard]] bool operator==(const CopyRange&) const noexcept = default;
    };

    // The range of the indices of a submesh that a draw takes, inside the draw range of its mesh.
    struct IndexRange {
        std::uint32_t first = 0;
        std::uint32_t count = 0;

        // The arguments of the indirect draw of a mesh whose indices the GPU counts, or no buffer.
        gpu::Device::Buffer arguments{};
    };

    std::uint64_t key = 0;
    std::uint32_t place = 0;
    std::uint32_t submesh = 0;
    std::uint32_t level = 0;

    // The arrival of the instance in its world, which settles the order of draws of equal keys.
    std::uint64_t order = 0;
    std::uint32_t copies = 1;
    std::uint32_t first = 0;
    std::uint32_t pass = 0;

    // How many shells each copy of a surface shader that draws in shells draws, with the first of the shells of the draw in the shells of its stream, and 0 for every other material.
    std::uint32_t shells = 0;
    std::uint32_t firstShell = 0;

    Part part = Part::Surface;

    // How much of the points of the surface draw while the level of detail of its instance changes, in the steps of `LodLevels3D`: above 0 for the level that comes, below 0 for the level that leaves, whose points are the ones that the other leaves out, and 0 for a surface that draws in full.
    std::int8_t fade = 0;

    // The arguments of the draws of the meshes of one pool that share a material, which the device reads from the arguments of the stream: the first of the draws holds their count with the place of its own arguments, and each later one is joined to it, so it draws alone only in a pass that takes no indirect draws.
    std::uint32_t arguments = 0;
    std::uint32_t joined = 0;
    bool follows = false;

    // The number of the task of its stream that culls the copies of the draw on the GPU, plus 1, and 0 for a draw that draws every copy.
    std::uint32_t culling = 0;

    // The copies of its batch that the draw covers.
    CopyRange range{};

    // The number of what cuts the instance as `ClipOwners3D::getNumber` gives it, which draws of one run share, where clip planes cross the instance, so the draw takes a program that cuts, and 0 for a draw that no plane crosses.
    std::uint32_t clips = 0;

    // Whether a decal, a probe or a light of the view that shines through more than the plain lights do reaches the instance, so its lit surfaces take the program that holds them.
    bool reached = false;

    // The place among the caps of the view of the one that a draw of a cap belongs to.
    std::uint32_t cap = 0;

    // The uniforms of the time of the world in the view block and the draw block, which a surface shader or a raw shader reads only when its hooks move with the time, and the one of the time that `Water3D` gives the ripples and the foam of its water.
    static constexpr std::array<std::string_view, 4> kTimeUniforms{"haylen_view_time", "haylen_view_previous_time", "haylen_draw_time", "water_time"};

    [[nodiscard]] static DrawItem3D::Queue getQueue(const Material3D& material) noexcept;
    [[nodiscard]] static DrawItem3D::Queue getDrawQueue(const Material3D& material) noexcept;
    [[nodiscard]] static DrawItem3D::Queue getDrawQueue(const DrawItem3D& draw) noexcept;

    // The material that a draw of a view draws with: the material of its submesh, or the material of the pass that it draws for.
    [[nodiscard]] static const Material3D& getPartedMaterial(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept;

    // What a draw of a cap draws with: the material of its face, or the one that marks its body, that of the body itself where its vertices move. The face and the wipe draw a quad of the size of the cap.
    [[nodiscard]] static bool isCap(const DrawItem3D& draw) noexcept;
    [[nodiscard]] static const Material3D& getCapMaterial(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept;
    [[nodiscard]] static const Material3D& getMarksMaterial() noexcept;
    [[nodiscard]] static RenderState3D getCapState(const DrawItem3D& draw) noexcept;
    [[nodiscard]] static RenderState3D getDrawState(const DrawItem3D& draw, const Material3D& material) noexcept;
    [[nodiscard]] static bool coversMask(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept;
    [[nodiscard]] static const Material3D& getDrawMaterial(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept;
    [[nodiscard]] static std::uint32_t getDeformBits(const Mesh3D& mesh) noexcept;
    [[nodiscard]] static std::optional<DrawItem3D::IndexRange> getIndexRange(const Mesh3D& mesh, const MeshData3D::Submesh& submesh) noexcept;
    [[nodiscard]] static bool isMoments(lighting3d::Light3D::ShadowFilter filter) noexcept;

    // Whether the draw draws the mirrored copies of its instances, which its key tells, the bits that the draw itself gives its pipelines, for its mirrored copies and its contour, the front faces of the pipelines of a set of bits, and the first record of the copies that the draw of a batch draws.
    [[nodiscard]] static bool isMirrored(const DrawItem3D& draw) noexcept;
    [[nodiscard]] static std::uint64_t getDrawBits(const DrawItem3D& draw, const Mesh3D& mesh) noexcept;
    [[nodiscard]] static std::uint64_t getCutBits(const DrawItem3D& draw) noexcept;
    [[nodiscard]] static bool readsScreenLight(const ViewState3D& view) noexcept;
    [[nodiscard]] static gpu::Device::FrontFace getFrontFace(std::uint64_t bits) noexcept;
    [[nodiscard]] static std::uint32_t getFirstCopy(const DrawItem3D& draw, const RenderWorld3D::Instances& instances) noexcept;
    [[nodiscard]] static std::uint32_t getDrawnCopies(const DrawItem3D& draw, const RenderWorld3D::Instances& instances) noexcept;
    [[nodiscard]] static bool isSoft(const Material3D& material) noexcept;
    [[nodiscard]] static bool readsTime(const Material3D& material);
    [[nodiscard]] static std::uint64_t makeKey(DrawItem3D::Queue queue, std::uint64_t pipeline, const Mesh3D& mesh, const Material3D& material, float distance, bool clouded) noexcept;
    [[nodiscard]] static bool isMasked(const Material3D::Options& options) noexcept;
    [[nodiscard]] static bool writesDepth(const Material3D::Options& options) noexcept;
    [[nodiscard]] static MeshState3D::AlphaDraw getAlphaDraw(const Material3D::Options& options, int samples, bool cuts = false) noexcept;
    [[nodiscard]] static std::uint32_t getOrderedBits(float distance) noexcept;
    [[nodiscard]] static const Material3D& getMaterial(const std::vector<Material3D>& materials, std::uint32_t slot) noexcept;

    // Everything of an instance besides its mesh and its materials that picks a program.
    [[nodiscard]] static std::uint64_t getInstanceTraits(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;

    // The planes that cut a draw of a view, and what they do to an instance in its views and in its shadows.
    [[nodiscard]] static ClipPlanes3D getDrawClip(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw, const Material3D& material);
    [[nodiscard]] static ClipPlanes3D::Side getClipSide(const ClipPlanes3D& clip, const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static ClipPlanes3D::Side getCasterSide(const RenderWorld3D::Instances& instances, std::uint32_t place, const Material3D& material);
    [[nodiscard]] static std::uint32_t getCullingCopies(const DrawItem3D& draw, const RenderWorld3D::Instances& instances);
    [[nodiscard]] static bool isCloud(const RenderWorld3D::Instances& instances, const DrawItem3D& draw) noexcept;
    [[nodiscard]] static AppliedState3D::Receiver getReceiver(const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t receiverLayers) noexcept;
    [[nodiscard]] static bool focusesCaustics(const Material3D& material) noexcept;
    [[nodiscard]] static MeshState3D getMeshState(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material, bool adds) noexcept;
    [[nodiscard]] static DrawItem3D takeCopy(const DrawItem3D& draw, const RenderWorld3D::Instances& instances, std::uint32_t member, std::uint32_t place);
    [[nodiscard]] static bool isWeighted(const ViewState3D& view, const RenderWorld3D::Instances& instances, const DrawItem3D& draw, const Material3D& material) noexcept;
    [[nodiscard]] static bool sharesTag(std::span<const std::string> tags, std::span<const std::string> wanted) noexcept;
    [[nodiscard]] static RenderState3D getViewState(const ViewState3D& view, const RenderState3D& render) noexcept;
    [[nodiscard]] static bool testsStencil(const ViewState3D& view, const Material3D& material) noexcept;
};

} // namespace haylen::graphics3d
