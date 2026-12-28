#include "play/ChaseCamera.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "play/Lens.hpp"

namespace marble {

using haylen::graphics3d::CameraControl3D;
using haylen::graphics3d::FollowControl3D;
using haylen::math::Quat;
using haylen::math::Ray3D;
using haylen::math::Vec2;
using haylen::math::Vec3;

ChaseCamera::ChaseCamera(Stage& owner, const Way& path, Vec3 target) : stage(owner), way(path), feeler(owner.makeShape(haylen::physics3d::CollisionShape3D::Sphere{.radius = kProbe})), camera(Lens::makeCamera(owner.getEngine())) {
    attach(target);
}

void ChaseCamera::attach(Vec3 target) {
    yaw = way.getYaw(kAhead);
    turned = 0.0F;
    camera.rotation = Quat::fromAxisAngle(Vec3::up(), yaw) * Quat::fromAxisAngle(Vec3::right(), kPitch);

    FollowControl3D::Options options;
    options.target = target;
    options.pivot = {0.0F, 0.7F, 0.0F};
    options.distance = kArm;
    options.minDistance = 1.6F;
    options.followSmoothing = 0.09F;
    options.turnSmoothing = 0.10F;
    options.probe = [this](const Ray3D& ray) { return probe(ray); };
    control = std::make_unique<FollowControl3D>(options);
    control->attach(camera);
}

std::optional<float> ChaseCamera::probe(const Ray3D& ray) const {
    const std::uint32_t mask = stage.getCategory("world") | stage.getCategory("crowns");
    const auto hit = stage.getPhysics().castShape(*feeler, {.position = ray.origin}, ray.direction * ray.length, {.mask = mask});
    return hit ? std::optional(hit->hit.fraction * ray.length) : std::nullopt;
}

void ChaseCamera::update(Vec3 target, float look, float aspect, float seconds) {
    turned += (look * kLookReach - turned) * (1.0F - std::exp(-5.0F * seconds));
    const float missing = haylen::math::Math::wrapAngle(way.getYaw(kAhead) - turned - yaw);
    const float turn = missing * (1.0F - std::exp(-kTurnPace * seconds));
    yaw += turn;

    // The control takes its turn as a drag in points, to the right for a turn to the right.
    CameraControl3D::Input input;
    input.rotate.x = -turn / control->getOptions().rotateSpeed;
    control->setTarget(target);
    control->update(camera, input, seconds);
    Lens::fit(camera, aspect);
}

void ChaseCamera::cut(Vec3 target) {
    attach(target);
    camera.cut();
}

Vec2 ChaseCamera::toWorld(Vec2 screen) const {
    const float sine = std::sin(yaw);
    const float cosine = std::cos(yaw);
    return {screen.x * cosine + screen.y * sine, screen.y * cosine - screen.x * sine};
}

} // namespace marble
