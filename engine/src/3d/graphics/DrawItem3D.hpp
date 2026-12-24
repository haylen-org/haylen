#pragma once

#include <cstdint>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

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

    // The place among the caps of the view of the one that a draw of a cap belongs to.
    std::uint32_t cap = 0;
};

} // namespace haylen::graphics3d
