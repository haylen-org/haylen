#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// The one instance that a part of a render world, such as a sprite or a set of lines, keeps in the world that holds it.
class PartInstance3D final {
  public:
    // Adds the instance or gives it what changed. The materials come beside the options, whose own list stays empty, so a part that moves in every frame allocates nothing.
    void show(RenderWorld3D& world, std::span<const Material3D> materials, RenderWorld3D::InstanceOptions options);
    void remove(RenderWorld3D& world) noexcept;

    [[nodiscard]] const std::optional<MeshInstance3D>& get() const noexcept {
        return instance;
    }
    [[nodiscard]] bool holds(MeshInstance3D value) const noexcept {
        return instance == value;
    }

    // Whether the options of a ray reach an instance of these layers and visibility while a world shows it.
    [[nodiscard]] bool isReached(std::uint32_t layers, bool visible, const RenderWorld3D::RaycastOptions& options) const noexcept {
        return instance && (layers & options.layers) != 0 && (visible || options.hidden);
    }

  private:
    std::optional<MeshInstance3D> instance;
};

} // namespace haylen::graphics3d
