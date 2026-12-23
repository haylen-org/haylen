#pragma once

#include <cstddef>
#include <cstdint>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"

namespace haylen::graphics3d {

// Everything that cuts one surface: the camera that sees it, the clip group of its instance with the groups around it, and its material.
class ClipOwners3D final {
  public:
    // The owners that cut the surface of an instance in the sight of a camera, or without one for a ray that no camera casts.
    ClipOwners3D(const Camera3D* camera, const ClipGroups3D& worldGroups, ClipGroup3D instanceGroup, const Material3D& surface) noexcept : sight(camera), groups(worldGroups), group(instanceGroup), material(surface) {}
    [[nodiscard]] static ClipOwners3D ofSurface(const Camera3D* camera, const RenderWorld3D::Instances& instances, std::size_t place, const Material3D& surface) noexcept;

    // The owners that cut the shadow of an instance: its material and its groups where they ask for it, and never a camera.
    [[nodiscard]] static ClipOwners3D ofShadow(const RenderWorld3D::Instances& instances, std::size_t place, const Material3D& surface) noexcept;

    // Whether any of the owners holds clip planes.
    [[nodiscard]] bool cuts() const noexcept;

    // The planes of all the owners. Throws `std::invalid_argument`, whose sentence gives the count of each owner, when they pass `ClipPlanes3D::kMaxPlanes` together.
    [[nodiscard]] ClipPlanes3D gather() const;

    // The material that closes the cuts through the surface, that of its own material or else of its groups, or null.
    [[nodiscard]] const Material3D* findCap() const noexcept;

    // A number above 0 that is the same for two surfaces of one material and one camera only where the same groups cut them.
    [[nodiscard]] std::uint32_t getNumber() const noexcept;

  private:
    [[nodiscard]] std::size_t countSight() const noexcept;
    [[nodiscard]] std::size_t countMaterial() const noexcept;

    const Camera3D* sight = nullptr;
    const ClipGroups3D& groups;
    ClipGroup3D group;
    const Material3D& material;
    bool shadow = false;
};

} // namespace haylen::graphics3d
