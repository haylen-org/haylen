#pragma once

namespace haylen::graphics3d {

// When a mesh gives way to one of its levels of detail: below a share of the narrower side of the view, or, for a level that knows its error, by the triangles of the level before it.
struct LodLimit3D {
    float screenSize = 0.0F;

    // The pixels across the sphere of the mesh at which the triangles of the level before it cover one pixel each, for a mesh that covers half of its circle and shows half of its triangles.
    float crowding = 0.0F;
    float error = 0.0F;
};

} // namespace haylen::graphics3d
