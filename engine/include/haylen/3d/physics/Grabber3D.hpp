#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// A hand that drags a dynamic body of a 3D world with a mouse, a finger or a controller. It holds the body by the point it took, and before every step it pulls that point toward its target with a soft spring, in C++, which acts on the point with the mass that the point has, the weight of the body and its turn around its center of mass, so a point far from the center of mass, even far outside a thin body, follows as calmly as one on it at any step, and whose push stays below `strength` times the weight of the body under standard gravity, so a heavy body follows slower than a light one and nothing it pulls flies off. A body that stops being dynamic or is destroyed slips out of the hand. The grabber acts every step of its world until it is destroyed, so it must go before its world.
class Grabber3D final : public WorldHelper3D {
  public:
    // The spring that pulls has its frequency in hertz and the ratio of its damping, where 1 stops without a swing.
    struct Spring {
        float frequency = 5.0F;
        float damping = 0.7F;
    };

    struct Options {
        float strength = 30.0F;
        Spring spring{};
        std::uint32_t mask = ~std::uint32_t{0};
    };

    // Throws `std::invalid_argument` for a strength, frequency or damping ratio that is not positive and finite.
    Grabber3D(PhysicsWorld3D& owner, const Options& settings);
    ~Grabber3D() override;

    Grabber3D(const Grabber3D&) = delete;
    Grabber3D& operator=(const Grabber3D&) = delete;

    // Stops the grabber at once and lets go of what it holds. Destroying a destroyed grabber does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Takes the first body that the ray hits, such as the ray under the pointer, when that body is dynamic, holds it by the point it hit and aims at that point, and tells whether it took one. Throws as `PhysicsWorld3D::raycast` does for the ray.
    bool grab(const math::Ray3D& ray);

    // Takes the body by a point in the world and aims at that point. Throws `std::invalid_argument` for a body that is not a live dynamic body of the world or a point that is not finite.
    void grab(const Body3D& body, math::Vec3 point);

    // Moves the point that the held body is pulled toward. Throws `std::invalid_argument` for a point that is not finite.
    void moveTo(math::Vec3 value);

    void release() noexcept;

    [[nodiscard]] bool isHolding() const noexcept {
        return held.has_value();
    }
    [[nodiscard]] const std::optional<Body3D>& getBody() const noexcept {
        return held;
    }

    // The point of the held body that the grabber pulls, in the world.
    [[nodiscard]] math::Vec3 getHandle() const;
    [[nodiscard]] math::Vec3 getTarget() const noexcept {
        return target;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws as the constructor does.
    void setOptions(const Options& value);

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "grabber3d";

    // The id in a saved state of a grabber that holds no body, which no body has.
    static constexpr std::uint64_t kNothing = ~std::uint64_t{0};

    static void check(const Options& value);

    // The impulse at the point of the body at the arm from its center of mass that changes the velocity of that point by `change`.
    [[nodiscard]] static math::Vec3 getImpulse(const Body3D& body, math::Vec3 arm, math::Vec3 change);
    [[nodiscard]] static math::DVec3 multiply(const math::Mat3& matrix, math::DVec3 value) noexcept;
    void update(float deltaSeconds);
    void shift(math::Vec3 offset);

    PhysicsWorld3D& world;
    Options options;
    core::Connection hook;
    core::Connection originHook;
    bool destroyed = false;
    std::optional<Body3D> held;

    // The point that the grabber holds, in the space of the body, from its position.
    math::Vec3 anchor{};
    math::Vec3 target{};
};

} // namespace haylen::physics3d
