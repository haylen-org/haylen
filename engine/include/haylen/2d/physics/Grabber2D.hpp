#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/WorldHelper2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class PhysicsWorld2D;

// Drags dynamic bodies with a mouse, a finger or a cursor alike. It takes the body nearest to a point within its pick radius, holds it by the point it took, and pulls that point toward a target with a soft spring whose force grows with everything joined to the body, so one hand of a ragdoll drags the whole figure and a heavy chain follows as well as a pebble. It holds the body with a target joint to the world and must go before its world.
class Grabber2D final : public WorldHelper2D {
  public:
    // The pick radius is in world units, and the mask holds the categories of the bodies it takes. The strength is the pull as a multiple of the weight under standard gravity, `math::Math::kStandardGravity`, of the bodies the held one is joined to, so the same strength drags a coin and a ragdoll alike.
    struct Options {
        float pickRadius = 0.0F;
        float strength = 30.0F;
        Joint2D::Spring spring{.frequency = 5.0F, .damping = 0.7F};
        std::uint32_t mask = ~std::uint32_t{0};
    };

    // Throws `std::invalid_argument` for a negative pick radius, or a strength, frequency or damping that is not positive.
    Grabber2D(PhysicsWorld2D& owner, const Options& settings);
    ~Grabber2D() override;

    Grabber2D(const Grabber2D&) = delete;
    Grabber2D& operator=(const Grabber2D&) = delete;

    // Takes the dynamic body nearest to the point, releasing the one it held, and returns it, or nothing when no dynamic body is within the pick radius. A point that the queries of the world refuse throws and leaves the held body in the hand.
    std::optional<Body2D> grab(math::Vec2 point);
    // Throws `std::invalid_argument` for a target that is not finite and keeps the one before.
    void moveTo(math::Vec2 value);
    void release();

    [[nodiscard]] bool isHolding() const;
    [[nodiscard]] std::optional<Body2D> getBody() const;
    [[nodiscard]] math::Vec2 getTarget() const noexcept {
        return target;
    }
    // Returns where the held point of the body is now, which draws the line of the drag.
    [[nodiscard]] math::Vec2 getHandle() const;
    // Returns the force the pull has, in world units, which `grab` sized for the bodies the held one is joined to.
    [[nodiscard]] float getForce() const;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    void setPickRadius(float value);
    void setStrength(float value);
    void setSpring(const Joint2D::Spring& value);

    // The state of the helper, as `WorldHelper2D` describes.
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte>& bytes) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    static constexpr const char* kPullMessage = "A grabber needs a positive \"strength\", and a \"spring\" with a positive \"frequency\" and \"damping\".";

    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "grabber2d";

    // What the hand holds in a saved state: the slot of the body and the place of the joint that pulls it among the joints of that body, which every world that takes the state shares.
    struct Hold {
        std::uint64_t slot = 0;
        std::uint64_t joint = 0;
        bool holding = false;
    };

    [[nodiscard]] Hold findHold() const;

    // Returns the mass of the body and of every dynamic body joined to it, directly or through others, and the pull that the strength gives it.
    [[nodiscard]] float getConnectedMass(const Body2D& body) const;
    [[nodiscard]] float getPull(const Body2D& body) const;

    PhysicsWorld2D& world;
    Options options;
    Body2D held;
    Joint2D joint;
    math::Vec2 target{};
    // The held point in the space of the body.
    math::Vec2 handle{};
    std::vector<Body2D> picked;

    // The ids that a save or a restore goes through.
    mutable std::vector<std::uint64_t> listed;
};

} // namespace haylen::physics2d
