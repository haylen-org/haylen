#pragma once

#include <optional>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The views of cameras whose near plane an oblique plane replaces, such as those of mirrors and portals. A view may end before that plane, such as that of a mirrored floor under a camera that looks at the sky, and then nothing of the world lies in it and no projection starts at the plane.
class ObliqueView3D final {
  public:
    // Whether a view of the size, in pixels, holds more than a sliver at its far end that lies past the oblique plane of its camera, which a view without such a plane always does, as does a camera on the wrong side of its plane, whose projection refuses it.
    [[nodiscard]] static bool reachesPlane(const Camera3D& camera, math::Vec2 size);

    // The camera that draws a view that ends before its oblique plane, whose image shows the background alone, or nothing for every other view, which its own camera draws.
    [[nodiscard]] static std::optional<Camera3D> findBackgroundCamera(const Camera3D& camera, math::Vec2 size);

  private:
    // The share of the distance to a far corner of the view that lies past the plane at least, which holds the rounding of the projections of every range of depth.
    static constexpr float kLeastShare = 1e-5F;
};

} // namespace haylen::graphics3d
