#include "haylen/3d/graphics/PluginCameraControl3D.hpp"

#include <utility>

namespace haylen::graphics3d {

PluginCameraControl3D::PluginCameraControl3D(CameraControl3DClient client, core::Lifetime added, const Camera3D& camera, const std::string& settings) : kind(client), lifetime(std::move(added)) {
    CameraControl3DClient::Options options;
    options.settings = settings;
    control = kind.create(getPose(camera), options);
}

PluginCameraControl3D::~PluginCameraControl3D() {
    if (!lifetime.isEnded()) {
        kind.destroy(control);
    }
}

void PluginCameraControl3D::attach(const Camera3D& camera) {
    if (!lifetime.isEnded()) {
        kind.attach(control, getPose(camera));
    }
}

void PluginCameraControl3D::update(Camera3D& camera, const Input& input, float deltaTime) {
    checkFrame(input, deltaTime);
    if (lifetime.isEnded()) {
        return;
    }

    CameraControl3DClient::Input given;
    given.rotate = input.rotate;
    given.pan = input.pan;
    given.zoom = input.zoom;
    given.move = input.move;
    given.roll = input.roll;
    given.focused = input.focus.has_value();
    given.focus = input.focus.value_or(math::Vec2{0.5F, 0.5F});
    given.aspect = input.aspect;
    given.fast = input.fast;
    given.reducedMotion = input.reducedMotion;
    given.targeted = target.has_value();
    given.target = target.value_or(math::Vec3{});
    const CameraControl3DClient::Pose pose = kind.update(control, getPose(camera), given, deltaTime);
    camera.position = pose.position;
    camera.rotation = pose.rotation;
    camera.fieldOfView = pose.fieldOfView;
}

void PluginCameraControl3D::shiftOrigin(const math::DVec3& offset) {
    if (target) {
        target = offset.rebase(*target);
    }

    if (!lifetime.isEnded()) {
        kind.shiftOrigin(control, offset);
    }
}

CameraControl3DClient::Pose PluginCameraControl3D::getPose(const Camera3D& camera) noexcept {
    CameraControl3DClient::Pose pose;
    pose.position = camera.position;
    pose.rotation = camera.rotation;
    pose.fieldOfView = camera.fieldOfView;
    return pose;
}

} // namespace haylen::graphics3d
