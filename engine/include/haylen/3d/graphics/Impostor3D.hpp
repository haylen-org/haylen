#pragma once

#include <cstdint>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

// What stands in for a far model on two triangles: the quad of the impostor surface shader of the engine, and the impostors that `Renderer3D::bakeImpostor` draws from the views of a model while the app runs.
class Impostor3D final {
  public:
    // The side in pixels of a view of a baked impostor, always a power of two, so no smaller mip level of its images mixes a view with the views beside it.
    static constexpr int kMinViewSize = 16;
    static constexpr int kMaxViewSize = 512;

    // The views of a bake: how many lie along each side of their square grid, the side of each one in pixels, about as many as the model spans on the screen where the impostor takes over, and whether they look from above the horizon alone, for a model that no camera sees from below.
    struct Options {
        int views = 12;
        int viewSize = 128;
        bool hemisphere = false;
    };

    // A baked impostor: the quad that takes the box of the model, and the material that shows the views of the model on it, or on the last level of detail that `addLevel` gave the model itself.
    struct Baked {
        Mesh3D mesh{};
        Material3D material{};
    };

    // The quad that the impostor surface shader of the engine draws a far model as, such as a tree of a forest: it stands upright from `0` to `1` along `y` and from `-0.5` to `0.5` along `x`, so the matrix of each copy sets its width and height with its axes, and the shader turns it around its vertical axis toward the camera and shows the frame of its atlas that faces the camera most.
    [[nodiscard]] static MeshData3D makeQuad();

    // The quad of a baked impostor, whose corners are corners of the box of the model, so whatever measures it finds that box, while the material stands it before the eye.
    [[nodiscard]] static MeshData3D makeQuad(const math::Box3D& box);

    // Adds the quad of a baked impostor to a mesh as its last level of detail, which draws while the mesh covers less than the share `screenSize` of the narrower side of the view, and returns the material slot that the level draws with, the first one that no submesh of the mesh takes. The instances and the batches of the mesh then change to the impostor as they change between any two levels. Throws `std::invalid_argument` for a mesh that `MeshData3D::validate` refuses, that has no normals or no texture coordinates, that takes a skin or morph targets, which an impostor does not follow, whose last level draws nothing, or whose last level starts at the share or below it.
    [[nodiscard]] static std::uint32_t addLevel(MeshData3D& data, float screenSize);
};

} // namespace haylen::graphics3d
