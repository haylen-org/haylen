#pragma once

#include <optional>

#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// The one instance that a sprite or a text of 3D keeps in the world that holds it.
class BillboardInstance3D final {
  public:
    // Adds the instance or gives it what changed, with the layers, the shadows, the visibility and the culling that the billboard says.
    void show(RenderWorld3D& world, const Billboard3D& billboard, RenderWorld3D::InstanceOptions options);
    void remove(RenderWorld3D& world) noexcept;
    [[nodiscard]] bool holds(MeshInstance3D value) const noexcept {
        return instance == value;
    }

  private:
    std::optional<MeshInstance3D> instance;
};

} // namespace haylen::graphics3d
