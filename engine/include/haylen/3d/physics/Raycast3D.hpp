#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// A ray that its world casts after every step, in C++, and whose closest hit stays until the next step, such as the check of a character for the ground under its feet or the sight of a turret, so the app reads a hit without casting it. A ray that moves with a body has its origin and direction in the space of that body and never hits it. The ray acts every step of its world until it is destroyed, so it must go before its world. A cast whose body ended hits nothing in the steps after it. A body to ignore that the world destroys leaves the list by itself.
class Raycast3D final {
  public:
    // The direction is scaled to a length of one, and a length of `math::Ray3D::length` without end reaches as far as the bodies of the world.
    struct Options {
        std::optional<Body3D> body{};
        math::Vec3 origin{};
        math::Vec3 direction{0.0F, -1.0F, 0.0F};
        float length = 1.0F;
        std::uint32_t mask = ~std::uint32_t{0};
        bool sensors = false;
        std::vector<Body3D> ignore{};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for a body of another world, a direction of zero or that is not finite, an origin that a query refuses, a length that is negative or not a number, and bodies to ignore that are not live bodies of the world.
    Raycast3D(PhysicsWorld3D& owner, Options settings);
    ~Raycast3D();

    Raycast3D(const Raycast3D&) = delete;
    Raycast3D& operator=(const Raycast3D&) = delete;

    // Stops the casts at once, before the object goes, and forgets the last hit. Destroying a destroyed ray cast does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Casts the ray now, as the step does, which suits a ray that the app moved since the step. Throws `std::logic_error` once the body it moves with or the cast is destroyed.
    void update();

    // The closest hit of the last cast, or nothing for a ray that hit nothing or that is not enabled.
    [[nodiscard]] const std::optional<RaycastHit3D>& getHit() const noexcept {
        return hit;
    }

    // The ray in the world as it stands now.
    [[nodiscard]] math::Ray3D getRay() const;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Each setter throws as the constructor does for its value, and the ray casts again at the next step.
    void setEnabled(bool value);
    void setOrigin(math::Vec3 value);
    void setDirection(math::Vec3 value);
    void setLength(float value);
    void setMask(std::uint32_t value);
    void setSensors(bool value);
    void setIgnore(std::vector<Body3D> value);

  private:
    static void checkDirection(math::Vec3 value);
    static void checkLength(float value);
    void step();
    void shift(math::Vec3 offset);

    PhysicsWorld3D& world;
    Options options;
    core::Connection hook;
    core::Connection originHook;
    bool destroyed = false;
    std::optional<RaycastHit3D> hit;

    // The bodies the ray skips, with the body it moves with, which every cast reuses.
    std::vector<Body3D> skipped;
};

} // namespace haylen::physics3d
