#pragma once

#include <array>
#include <optional>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The space that an occluder hides from an eye: the part behind the plane of the occluder inside the pyramid from the eye through its edges.
class OcclusionVolume3D final {
  public:
    // The volume of the occluder seen from the eye, or nothing when the eye lies in the plane of the occluder or the occluder has no area.
    [[nodiscard]] static std::optional<OcclusionVolume3D> fromOccluder(const RenderWorld3D::Occluder& occluder, math::Vec3 eye) noexcept;

    // Whether the whole sphere lies inside the volume, so nothing of it shows past the occluder.
    [[nodiscard]] bool hides(const math::Sphere3D& sphere) const noexcept;

    // How much of the sight of the eye the occluder covers, as its area seen face on over the cube of its distance, which ranks the occluders of a view.
    [[nodiscard]] float getCover() const noexcept {
        return cover;
    }

  private:
    // The planes face into the volume, so a point inside it lies in front of all of them.
    std::array<math::Plane3D, 5> planes{};
    float cover = 0.0F;

    // The shortest normal that the planes of a volume take, below which the occluder or the eye has no area or no side.
    static constexpr float kMinNormal = 1e-6F;
};

} // namespace haylen::graphics3d
