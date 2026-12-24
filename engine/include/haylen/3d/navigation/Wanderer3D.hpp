#pragma once

#include <cstdint>

#include "haylen/3d/navigation/SteeringAgent3D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::navigation3d {

// Keeps the heading of a wandering agent between frames, on the ground around the up axis. The target circles a point ahead of the agent and drifts by a random amount each step, which gives smooth, unpredictable motion, in meters.
class Wanderer3D final {
  public:
    struct Settings {
        float distance = 2.0F;
        float radius = 1.0F;
        float jitter = 4.0F;
    };

    explicit Wanderer3D(std::uint64_t seed = 1, const Settings& value = kDefaultSettings);

    // Throws as `SteeringAgent3D::seek` does for an agent whose position is not finite.
    [[nodiscard]] math::Vec3 steer(const SteeringAgent3D& agent, float deltaSeconds);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }
    void setSettings(const Settings& value) noexcept {
        settings = value;
    }

  private:
    static const Settings kDefaultSettings;

    // Returns the unit vector on the ground at the angle around the up axis, where 0 looks along `Vec3::forward()`.
    [[nodiscard]] static math::Vec3 onGround(float yaw) noexcept;

    math::Random random;
    Settings settings;
    float angle = 0.0F;
};

} // namespace haylen::navigation3d
