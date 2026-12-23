#pragma once

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::particles3d {

// Where an emitter stands, and the way between the three spaces of its particles: the world, the space of the emitter, which its position and rotation place, and the space that its particles live in, which is one of the two.
class EmitterPlace3D final {
  public:
    math::Vec3 position{};
    float scale = 1.0F;

    // Whether the particles live in the space of the emitter.
    bool local = false;

    void setRotation(const math::Quat& value) {
        rotation = value.getNormalized();
        inverse = rotation.getInverse();
    }
    [[nodiscard]] const math::Quat& getRotation() const noexcept {
        return rotation;
    }

    // The emitter position in the space of the particles.
    [[nodiscard]] math::Vec3 getCenter() const noexcept {
        return local ? math::Vec3{} : position;
    }

    [[nodiscard]] math::Vec3 toWorld(math::Vec3 point) const noexcept {
        return local ? position + rotation.rotate(point) : point;
    }
    [[nodiscard]] math::Vec3 toWorldDirection(math::Vec3 direction) const noexcept {
        return local ? rotation.rotate(direction) : direction;
    }
    [[nodiscard]] math::Vec3 fromWorld(math::Vec3 point) const noexcept {
        return local ? inverse.rotate(point - position) : point;
    }
    [[nodiscard]] math::Vec3 fromWorldDirection(math::Vec3 direction) const noexcept {
        return local ? inverse.rotate(direction) : direction;
    }
    [[nodiscard]] math::Vec3 toEmitter(math::Vec3 point) const noexcept {
        return local ? point : inverse.rotate(point - position);
    }
    [[nodiscard]] math::Vec3 fromEmitter(math::Vec3 point) const noexcept {
        return local ? point : position + rotation.rotate(point);
    }
    [[nodiscard]] math::Vec3 fromEmitterDirection(math::Vec3 direction) const noexcept {
        return local ? direction : rotation.rotate(direction);
    }

  private:
    math::Quat rotation = math::Quat::identity();
    math::Quat inverse = math::Quat::identity();
};

} // namespace haylen::particles3d
