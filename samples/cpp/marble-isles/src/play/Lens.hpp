#pragma once

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/core/Engine.hpp"

namespace marble {

// The look of every view of the game: its lens, its tones and the effects that the device takes.
class Lens final {
  public:
    [[nodiscard]] static haylen::graphics3d::Camera3D makeCamera(haylen::core::Engine& engine);

    // Opens the lens on an upright screen, so the way ahead stays as wide as it is on a lying one.
    static void fit(haylen::graphics3d::Camera3D& camera, float aspect);

    // The width of the screen over its height.
    [[nodiscard]] static float getAspect(haylen::core::Engine& engine);

  private:
    static constexpr float kFieldOfView = 0.89F;
    static constexpr float kNarrowest = 0.62F;
};

} // namespace marble
