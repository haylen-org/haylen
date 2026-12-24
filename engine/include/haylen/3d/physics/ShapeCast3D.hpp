#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// A solid shape that its world moves by its motion after every step, in C++, and whose closest hit stays until the next step, such as the feet of a character that look for ground wider than a ray, or the reach of a sword. A shape that overlaps a body where it starts hits it at the fraction 0. A cast that moves with a body has its position, rotation and motion in the space of that body and never hits it. The cast acts every step of its world until it is destroyed, so it must go before its world. A cast whose body ended hits nothing in the steps after it. A body to ignore that the world destroys leaves the list by itself.
class ShapeCast3D final {
  public:
    struct Options {
        std::optional<Body3D> body{};
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 motion{0.0F, -1.0F, 0.0F};
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::vector<Body3D> ignore{};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for a body of another world, a missing shape or one that a query refuses, a position, rotation or motion that a query refuses, and bodies to ignore that are not live bodies of the world.
    ShapeCast3D(PhysicsWorld3D& owner, Options settings);
    ~ShapeCast3D();

    ShapeCast3D(const ShapeCast3D&) = delete;
    ShapeCast3D& operator=(const ShapeCast3D&) = delete;

    // Stops the casts at once, before the object goes, and forgets the last hit. Destroying a destroyed shape cast does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Casts the shape now, as the step does, which suits a cast that the app moved since the step. Throws `std::logic_error` once the body it moves with or the cast is destroyed.
    void update();

    // The closest hit of the last cast, or nothing for a cast that hit nothing or that is not enabled.
    [[nodiscard]] const std::optional<RaycastHit3D>& getHit() const noexcept {
        return hit;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Each setter throws as the constructor does for its value, and the shape casts again at the next step.
    void setEnabled(bool value);
    void setShape(std::shared_ptr<const CollisionShape3D> value);
    void setPosition(math::Vec3 value);
    void setRotation(const math::Quat& value);
    void setMotion(math::Vec3 value);
    void setMask(std::uint32_t value);
    void setSensors(bool value);
    void setIgnore(std::vector<Body3D> value);

  private:
    void checkShape(const std::shared_ptr<const CollisionShape3D>& value) const;
    void step();
    void shift(math::Vec3 offset);

    PhysicsWorld3D& world;
    Options options;
    core::Connection hook;
    core::Connection originHook;
    bool destroyed = false;
    std::optional<RaycastHit3D> hit;

    // The bodies the cast skips, with the body it moves with, which every cast reuses.
    std::vector<Body3D> skipped;
};

} // namespace haylen::physics3d
