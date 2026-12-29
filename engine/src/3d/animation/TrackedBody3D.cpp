#include "haylen/3d/animation/TrackedBody3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/animation/SkeletonRest3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

using Joint = xr::Body::Joint;

TrackedBody3D::TrackedBody3D(Settings value) : settings(std::move(value)) {
    if (settings.bones.empty()) {
        throw std::invalid_argument("A tracked body needs a bone for one joint of the body at least.");
    }

    if (!settings.forward.isFinite() || !settings.up.isFinite() || math::Vec3::cross(settings.forward, settings.up).isZero()) {
        throw std::invalid_argument("A tracked body needs a forward direction and an up direction of finite numbers that do not run along each other.");
    }

    if (!std::isfinite(settings.scale) || settings.scale <= 0.0F) {
        throw std::invalid_argument(std::format("The scale of a tracked body is a finite number above zero, while it was given {}.", settings.scale));
    }

    if (!(settings.minConfidence >= 0.0F && settings.minConfidence <= 1.0F)) {
        throw std::invalid_argument(std::format("The lowest confidence of a tracked body is from 0 to 1, while it was given {}.", settings.minConfidence));
    }
}

// The joints of the person have no turn in the pose of a T, so each bone keeps the rotation that takes the avatar at rest, turned to look along negative z with its limbs stretched as those of a T, into the rest rotation of the bone.
void TrackedBody3D::bind(const Skeleton3D& skeleton) {
    const SkeletonRest3D rest(skeleton);
    const math::Quat facing = math::Quat::lookRotation(settings.forward, settings.up).getInverse();
    std::vector<Mapped> found;
    for (const auto& [joint, name] : settings.bones) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The tracked body names the bone \"{}\", which the skeleton lacks.", name));
        }

        if (std::ranges::find(found, *bone, &Mapped::bone) != found.end()) {
            throw std::invalid_argument(std::format("The tracked body moves the bone \"{}\" by two joints. Give each joint a bone of its own.", name));
        }

        found.push_back({.joint = joint, .bone = *bone, .offset = align(skeleton, rest, joint, facing) * facing * rest.getModelTransform(*bone).rotation});
    }

    std::ranges::sort(found, {}, &Mapped::bone);
    mapped = std::move(found);
}

// The turns of the joints come into the space of the skeleton through the transform of the target, and the bones turn from the hips down, so each bone turns under the bones above it as they turned.
void TrackedBody3D::apply(ModifierPose3D& pose) {
    const xr::Body* body = pose.findBody();
    if (body == nullptr) {
        return;
    }

    const math::Transform3D origin = pose.resolve(getTarget());
    for (const Mapped& entry : mapped) {
        const xr::TrackingClient::BodyJoint& joint = body->getJoint(entry.joint);
        if (!joint.location.tracked || joint.confidence < settings.minConfidence) {
            continue;
        }

        math::Transform3D model = pose.getModelTransform(entry.bone);
        model.rotation = (origin.rotation * joint.location.pose.orientation * entry.offset).getNormalized();
        if (entry.joint == Joint::Hips && settings.move) {
            model.position = origin.apply(joint.location.pose.position * settings.scale);
        }

        pose.setModelTransform(entry.bone, model);
    }
}

// A hand lies along its forearm at rest, so it takes the limb of the forearm.
const TrackedBody3D::Limb* TrackedBody3D::findLimb(Joint joint) noexcept {
    static constexpr std::array<Limb, 8> kLimbs{{
        {Joint::LeftUpperArm, Joint::LeftLowerArm, {-1.0F, 0.0F, 0.0F}},
        {Joint::LeftLowerArm, Joint::LeftHand, {-1.0F, 0.0F, 0.0F}},
        {Joint::RightUpperArm, Joint::RightLowerArm, {1.0F, 0.0F, 0.0F}},
        {Joint::RightLowerArm, Joint::RightHand, {1.0F, 0.0F, 0.0F}},
        {Joint::LeftUpperLeg, Joint::LeftLowerLeg, {0.0F, -1.0F, 0.0F}},
        {Joint::LeftLowerLeg, Joint::LeftFoot, {0.0F, -1.0F, 0.0F}},
        {Joint::RightUpperLeg, Joint::RightLowerLeg, {0.0F, -1.0F, 0.0F}},
        {Joint::RightLowerLeg, Joint::RightFoot, {0.0F, -1.0F, 0.0F}},
    }};

    Joint limb = joint;
    if (joint == Joint::LeftHand) {
        limb = Joint::LeftLowerArm;
    } else if (joint == Joint::RightHand) {
        limb = Joint::RightLowerArm;
    }

    const auto found = std::ranges::find(kLimbs, limb, &Limb::joint);
    return found == kLimbs.end() ? nullptr : &*found;
}

math::Quat TrackedBody3D::align(const Skeleton3D& skeleton, const SkeletonRest3D& rest, Joint joint, const math::Quat& facing) const {
    const Limb* limb = findLimb(joint);
    const auto from = limb == nullptr ? settings.bones.end() : settings.bones.find(limb->joint);
    const std::optional<std::size_t> bone = from == settings.bones.end() ? std::nullopt : skeleton.findBone(from->second);
    if (!bone) {
        return {};
    }

    const auto to = settings.bones.find(limb->next);
    const std::optional<std::size_t> next = to == settings.bones.end() ? std::nullopt : skeleton.findBone(to->second);
    const std::optional<math::Vec3> way = next ? std::optional<math::Vec3>(rest.getModelTransform(*next).position - rest.getModelTransform(*bone).position) : rest.findForward(*bone);
    return way && !way->isZero() ? math::Quat::between(facing.rotate(*way), limb->direction) : math::Quat{};
}

std::shared_ptr<TrackedBody3D> TrackedBody3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "bones", "forward", "up", "scale", "move", "minConfidence"});
    Settings value;
    const core::JsonReader bones = description.at("bones");
    bones.requireObject();
    for (const auto& [name, bone] : bones.getValue().items()) {
        const std::optional<Joint> joint = core::EnumNames<Joint>::fromName(name);
        if (!joint) {
            throw std::invalid_argument(std::format("The tracked body names the joint \"{}\", which the body of XR lacks.", name));
        }

        value.bones.insert_or_assign(*joint, bones.at(name).readText());
    }

    description.readInto("forward", value.forward);
    description.readInto("up", value.up);
    value.scale = description.readFloat("scale", value.scale);
    value.move = description.readBool("move", value.move);
    value.minConfidence = description.readFloat("minConfidence", value.minConfidence);
    return std::make_shared<TrackedBody3D>(std::move(value));
}

} // namespace haylen::animation3d
