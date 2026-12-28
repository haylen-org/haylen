#pragma once

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Vec3.hpp"
#include <cstdint>
#include <string_view>

namespace haylen::physics3d {

class ForceField3D;
class PhysicsWorld3D;

// A boat of a 3D world: a dynamic body that floats on the water of a buoyancy force field, which a propeller at a point of its hull pushes and whose rudder steers by turning that push. The water holds the hull more across its direction than along it, so the boat goes where it points instead of sliding sideways, and slows its turns. Before every step, in C++, the boat pushes while its propeller is under the surface and drags while its hull touches the water. A boat without input only slows its hull, and a hull that sleeps it leaves alone, so a boat in still water falls asleep as the water lets it. A body that is destroyed or stops being dynamic, or water that is destroyed or stops being water, leaves the boat without effect. The boat acts every step of its world until it is destroyed, so it must go before its world and its water.
class Boat3D final : public WorldHelper3D {
  public:
    // The propeller pushes at `thrustPoint` of the body, along its `forward`, with at most `maxThrust` newtons, and the rudder turns the push around the `up` of the body by at most `maxRudderAngle` radians. The drags are the rates per second at which the hull loses its speed through the water along its direction, across it and in turns around its up direction, so a drag of 1 takes away about 63 percent of that speed each second. Points and directions are in the space of the body.
    struct Options {
        Body3D body{};
        math::Vec3 thrustPoint{0.0F, 0.0F, 2.0F};
        math::Vec3 forward = math::Vec3::forward();
        math::Vec3 up{0.0F, 1.0F, 0.0F};
        float maxThrust = 5000.0F;
        float maxRudderAngle = 0.5F;
        float forwardDrag = 0.1F;
        float sideDrag = 2.0F;
        float turnDrag = 1.0F;
    };

    // What the pilot does: the throttle from -1, full astern, to 1, and the rudder from -1, left, to 1, right.
    struct Input {
        float forward = 0.0F;
        float right = 0.0F;
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a body that is not a live dynamic body of the world, water that is not a buoyancy field of the world, directions that are not of length one or not at a right angle, a thrust point that is not finite, and thrust, rudder and drags that are negative or not finite, and `std::logic_error` once the world is destroyed.
    Boat3D(PhysicsWorld3D& owner, const ForceField3D& water, const Options& settings);
    ~Boat3D() override;

    Boat3D(const Boat3D&) = delete;
    Boat3D& operator=(const Boat3D&) = delete;

    // Stops the boat at once and leaves its body to the world. Destroying a destroyed boat does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return !destroyed;
    }

    // Throws `std::invalid_argument` for values out of their ranges, and `std::logic_error` once the boat is destroyed. A throttle wakes the body.
    [[nodiscard]] Input getInput() const;
    void setInput(const Input& value);

    // Whether the hull touched the water in the last step.
    [[nodiscard]] bool isInWater() const noexcept {
        return inWater;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "boat3d";

    void check() const;
    void requireLive() const;
    void update(float deltaSeconds);
    [[nodiscard]] bool touchesWater(math::Vec3 surfaceUp) const;
    void drag(math::Vec3 forward, math::Vec3 up, float deltaSeconds);
    void push(math::Vec3 forward, math::Vec3 up);

    PhysicsWorld3D& world;
    const ForceField3D& water;
    Options options;
    core::Connection hook;
    bool destroyed = false;
    Input input{};
    bool inWater = false;
};

} // namespace haylen::physics3d
