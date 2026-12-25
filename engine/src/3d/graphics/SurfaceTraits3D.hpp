#pragma once

namespace haylen::graphics3d {

// What the surfaces of a view ask of its passes, beyond their own programs, such as a depth to read, which a preparation of a few of them takes along.
struct SurfaceTraits3D {
    bool weighted = false;
    bool blended = false;
    bool untoned = false;
    bool stencil = false;
    bool transmissive = false;
    bool soft = false;
    bool splats = false;
    bool surfaces = false;
    bool effects = false;
};

} // namespace haylen::graphics3d
