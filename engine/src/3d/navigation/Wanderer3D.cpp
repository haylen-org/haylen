#include "haylen/3d/navigation/Wanderer3D.hpp"

#include "haylen/math/Math.hpp"

namespace haylen::navigation3d {

const Wanderer3D::Settings Wanderer3D::kDefaultSettings{};

Wanderer3D::Wanderer3D(std::uint64_t seed, const Settings& value) : random(seed), settings(value) {}

math::Vec3 Wanderer3D::onGround(float yaw) noexcept {
    return {-math::Math::sin(yaw), 0.0F, -math::Math::cos(yaw)};
}

math::Vec3 Wanderer3D::steer(const SteeringAgent3D& agent, float deltaSeconds) noexcept {
    angle += random.range(-1.0F, 1.0F) * settings.jitter * deltaSeconds;
    const bool still = agent.velocity.x == 0.0F && agent.velocity.z == 0.0F;
    const float heading = still ? 0.0F : math::Math::atan2(-agent.velocity.x, -agent.velocity.z);
    const math::Vec3 ahead = agent.position + onGround(heading) * settings.distance;
    return agent.seek(ahead + onGround(heading + angle) * settings.radius);
}

} // namespace haylen::navigation3d
