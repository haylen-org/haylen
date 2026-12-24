#pragma once

#include <cstddef>
#include <vector>

#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The scene that the file of a model shows, at rest and without nodes: where each mesh and each cloud of splats of it lies in the space of the model.
class RestingModel3D final {
  public:
    // A node of the file that draws a mesh or a cloud, and its matrix in the space of the model, the identity for a skinned mesh, whose joints place it.
    struct Placement {
        std::size_t node = 0;
        math::Mat4 transform = math::Mat4::identity();
    };

    // The placements in the order of the nodes of the scene, without the nodes that the file hides and those under them.
    [[nodiscard]] static std::vector<Placement> getPlacements(const Model3D& model);

    // The box around everything that the placements draw, or an empty box for a model that draws nothing.
    [[nodiscard]] static math::Box3D getBounds(const Model3D& model);

  private:
    static void place(const Model3D& model, std::size_t node, const math::Mat4& parent, std::vector<Placement>& placements);
};

} // namespace haylen::graphics3d
