#pragma once

#include <cstddef>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Spline3D.hpp"

namespace haylen::graphics3d {

// Bends meshes along a curve in the vertex stage, as `MeshTools3D::bend` does on the CPU, so a mesh follows a curve that changes or moves along it in every frame without new vertices. The `bend` surface shader of the engine takes the bend, and so does every surface shader that pastes the block `haylen_bend3d` of `haylen/3d/bend3d.glsl`.
class Bend3D final {
  public:
    // The frames of the curve that the shader reads, spread evenly along it.
    static constexpr std::size_t kFrames = 64;

    Bend3D() = delete;

    // Writes the bend of a mesh with the box along the curve into a material, and returns a box around the bent mesh in the space of the mesh, which its instances take as their bounds. The place of the write before stays in the material, so the motion of a mesh that moves along the curve reaches the effects of the screen, and a mesh that stops takes one more write of its place. Throws `std::invalid_argument` for a material whose shader takes no bend, a box or an offset that is not finite, or a curve without a direction somewhere.
    static math::Box3D write(Material3D& material, const math::Box3D& box, const math::Spline3D& curve, const MeshTools3D::BendOptions& options);
};

} // namespace haylen::graphics3d
