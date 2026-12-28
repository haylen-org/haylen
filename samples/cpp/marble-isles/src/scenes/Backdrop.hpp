#pragma once

#include <cstddef>
#include <memory>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/core/Engine.hpp"
#include "world/CourseWorld.hpp"

namespace marble {

// A course behind the menus, which a camera flies over slowly.
class Backdrop final {
  public:
    Backdrop(haylen::core::Engine& owner, std::size_t course);

    void update(float seconds);
    void render() const;

  private:
    // The seconds that a flight along the way takes, there and back.
    static constexpr float kFlight = 110.0F;

    haylen::core::Engine& engine;
    std::unique_ptr<CourseWorld> world;
    haylen::graphics3d::Camera3D camera;
    float time = 0.0F;
};

} // namespace marble
