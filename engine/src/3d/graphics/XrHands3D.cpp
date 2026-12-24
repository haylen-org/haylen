#include "haylen/3d/graphics/XrHands3D.hpp"

#include <algorithm>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "math/ColorCheck.hpp"

namespace haylen::graphics3d {

void XrHands3D::Options::check() const {
    math::ColorCheck::check(color, "color", "the hands of XR");
    math::ColorCheck::check(activeColor, "activeColor", "the hands of XR");
}

XrHands3D::XrHands3D(graphics::Device& graphics, std::shared_ptr<RenderWorld3D> target, const Options& value) : device(graphics), world(std::move(target)), options(value) {
    if (world == nullptr) {
        throw std::invalid_argument("The hands of XR need a world to draw into.");
    }

    options.check();
}

void XrHands3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

XrHands3D::~XrHands3D() {
    if (!prepared) {
        return;
    }

    for (const Model& model : models) {
        for (const MeshInstance3D joint : model.joints) {
            removeInstance(joint);
        }

        for (const MeshInstance3D bone : model.bones) {
            removeInstance(bone);
        }
    }
}

// A joint is a sphere and a bone a cylinder, each of radius 1 and the bone 1 meter long along y, which every update scales to the hand.
void XrHands3D::prepare() {
    if (prepared) {
        return;
    }

    jointMesh = Mesh3D::create(device, Primitives3D::icosphere({.radius = 1.0F, .subdivisions = 2}), {.contour = false});
    boneMesh = Mesh3D::create(device, Primitives3D::cylinder({.topRadius = 1.0F, .bottomRadius = 1.0F, .height = 1.0F, .radialSegments = 10, .capped = false}), {.contour = false});
    material = Material3D::create({.model = Material3D::Model::Unlit, .baseColor = math::Color::white()});
    for (Model& model : models) {
        for (MeshInstance3D& joint : model.joints) {
            joint = world->add({.mesh = jointMesh, .materials = {material}, .tint = options.color, .layers = options.layers, .castsShadows = false, .visible = false});
        }

        for (MeshInstance3D& bone : model.bones) {
            bone = world->add({.mesh = boneMesh, .materials = {material}, .tint = options.color, .layers = options.layers, .castsShadows = false, .visible = false});
        }
    }

    prepared = true;
}

void XrHands3D::update(const xr::Session& session, const Camera3D& camera) {
    if (!session.isRunning()) {
        if (prepared) {
            hide(models[0]);
            hide(models[1]);
        }

        return;
    }

    prepare();
    const std::span<const xr::Hand> hands = session.getHands();
    for (std::size_t index = 0; index < models.size(); ++index) {
        if (hands[index].tracked) {
            place(models[index], hands[index], camera);
        } else {
            hide(models[index]);
        }
    }
}

void XrHands3D::place(Model& model, const xr::Hand& hand, const Camera3D& camera) {
    std::array<math::Vec3, xr::Hand::kJoints> positions{};
    for (std::size_t index = 0; index < xr::Hand::kJoints; ++index) {
        const xr::TrackingClient::Joint& joint = hand.joints[index];
        positions[index] = camera.position + camera.rotation.rotate(joint.location.pose.position);
        const bool shown = options.joints && joint.location.tracked;
        world->setVisible(model.joints[index], shown);
        if (!shown) {
            continue;
        }

        const float radius = getRadius(joint);
        const auto kind = static_cast<xr::Hand::Joint>(index);
        const bool pinching = kind == xr::Hand::Joint::ThumbTip || kind == xr::Hand::Joint::IndexTip;
        world->setTransform(model.joints[index], math::Mat4::compose(positions[index], camera.rotation * joint.location.pose.orientation, {radius, radius, radius}));
        world->setTint(model.joints[index], pinching ? math::Color::lerp(options.color, options.activeColor, hand.pinch) : options.color);
        world->setLayers(model.joints[index], options.layers);
    }

    // A bone shows while both of its joints are tracked and apart.
    for (std::size_t index = 0; index < xr::Hand::kBones.size(); ++index) {
        const auto [from, to] = xr::Hand::kBones[index];
        const xr::TrackingClient::Joint& start = hand.getJoint(from);
        const xr::TrackingClient::Joint& end = hand.getJoint(to);
        const math::Vec3 reach = positions[static_cast<std::size_t>(to)] - positions[static_cast<std::size_t>(from)];
        const float length = reach.getLength();
        const bool shown = options.bones && start.location.tracked && end.location.tracked && length > 0.0F;
        world->setVisible(model.bones[index], shown);
        if (!shown) {
            continue;
        }

        const float radius = std::min(getRadius(start), getRadius(end)) * kBoneShare;
        const math::Vec3 middle = positions[static_cast<std::size_t>(from)] + reach * 0.5F;
        world->setTransform(model.bones[index], math::Mat4::compose(middle, math::Quat::between(math::Vec3::up(), reach / length), {radius, length, radius}));
        world->setTint(model.bones[index], options.color);
        world->setLayers(model.bones[index], options.layers);
    }
}

void XrHands3D::hide(const Model& model) {
    for (const MeshInstance3D joint : model.joints) {
        world->setVisible(joint, false);
    }

    for (const MeshInstance3D bone : model.bones) {
        world->setVisible(bone, false);
    }
}

float XrHands3D::getRadius(const xr::TrackingClient::Joint& joint) noexcept {
    return joint.radius > 0.0F ? joint.radius : kJointRadius;
}

void XrHands3D::removeInstance(MeshInstance3D instance) {
    if (world->contains(instance)) {
        world->remove(instance);
    }
}

} // namespace haylen::graphics3d
