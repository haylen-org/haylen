#include "haylen/3d/animation/TrackedHand3D.hpp"

#include <algorithm>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

using Joint = xr::Hand::Joint;

TrackedHand3D::TrackedHand3D(Settings value) : settings(std::move(value)) {
    if (settings.hand == xr::SessionClient::Handedness::None) {
        throw std::invalid_argument("A tracked hand is the left or the right hand.");
    }

    if (!settings.bones.contains(Joint::Wrist)) {
        throw std::invalid_argument("A tracked hand needs a bone for the joint \"wrist\".");
    }

    for (const auto& [joint, bone] : settings.bones) {
        if (!getNext(joint)) {
            throw std::invalid_argument(std::format("The tracked hand maps the joint \"{}\" to the bone \"{}\", while that joint has no joint after it on its finger. Map the joints before the tips.", core::EnumNames<Joint>::name(joint), bone));
        }
    }

    if (!settings.up.isFinite() || settings.up.isZero()) {
        throw std::invalid_argument("A tracked hand needs an up direction of finite numbers that is not zero.");
    }

    if (settings.arm) {
        reach = std::make_unique<TwoBoneIk3D>(TwoBoneIk3D::Settings{.upper = settings.arm->upper, .middle = settings.arm->middle, .end = settings.bones.at(Joint::Wrist), .pole = settings.arm->pole, .matchRotation = true});
    }
}

// Each bone keeps the rotation that takes the frame of its joint at rest, which looks along the finger with the back of the hand toward the up direction, into its rest rotation, so the rest pose of the avatar is the flat hand of the person.
void TrackedHand3D::bind(const Skeleton3D& skeleton) {
    const std::vector<math::Transform3D> rest = restModels(skeleton);
    const math::Vec3 up = settings.up.getNormalized();
    std::vector<Mapped> found;
    for (const auto& [joint, name] : settings.bones) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The tracked hand names the bone \"{}\", which the skeleton lacks.", name));
        }
        if (std::ranges::find(found, *bone, &Mapped::bone) != found.end()) {
            throw std::invalid_argument(std::format("The tracked hand moves the bone \"{}\" by two joints. Give each joint a bone of its own.", name));
        }

        const Joint next = *getNext(joint);
        const auto nextName = settings.bones.find(next);
        const std::optional<std::size_t> nextBone = nextName == settings.bones.end() ? std::nullopt : skeleton.findBone(nextName->second);
        const std::optional<math::Vec3> forward = nextBone ? std::optional<math::Vec3>(rest[*nextBone].position - rest[*bone].position) : restForward(skeleton, rest, *bone);
        if (!forward || math::Vec3::cross(*forward, up).getLength() <= 1e-6F * forward->getLength()) {
            throw std::invalid_argument(std::format("The bone \"{}\" of the tracked hand needs a bone under it that lies across the up direction of the hand at rest.", name));
        }

        found.push_back({.joint = joint, .next = next, .bone = *bone, .offset = math::Quat::lookRotation(*forward, up).getInverse() * rest[*bone].rotation});
    }

    std::ranges::sort(found, {}, &Mapped::bone);
    if (reach) {
        reach->bind(skeleton);
    }
    mapped = std::move(found);
}

// The joints come into the space of the skeleton through the transform of the target, and the bones turn from the wrist down, so each finger bone turns under the bones above it as they turned.
void TrackedHand3D::apply(ModifierPose3D& pose) {
    const xr::Hand* hand = pose.findHand(settings.hand);
    if (hand == nullptr) {
        return;
    }

    const math::Transform3D origin = pose.resolve(getTarget());
    for (const Mapped& entry : mapped) {
        const xr::SessionClient::Location& joint = hand->getJoint(entry.joint).location;
        const xr::SessionClient::Location& next = hand->getJoint(entry.next).location;
        if (!joint.tracked || !next.tracked) {
            continue;
        }

        const math::Vec3 at = origin.apply(joint.pose.position);
        const math::Vec3 forward = origin.apply(next.pose.position) - at;
        const math::Vec3 up = (origin.rotation * joint.pose.orientation).rotate(math::Vec3::up());
        if (math::Vec3::cross(forward, up).getLength() <= 1e-6F * forward.getLength()) {
            continue;
        }

        const math::Quat rotation = math::Quat::lookRotation(forward, up) * entry.offset;
        math::Transform3D model = pose.getModel(entry.bone);
        model.rotation = rotation;
        if (entry.joint != Joint::Wrist) {
            pose.setModel(entry.bone, model);
            continue;
        }

        model.position = at;
        if (reach) {
            reach->setTarget({.transform = pose.getWorld() * model});
            reach->apply(pose);
            continue;
        }

        pose.setModel(entry.bone, model);
    }
}

std::optional<Joint> TrackedHand3D::getNext(Joint joint) noexcept {
    if (joint == Joint::Wrist) {
        return Joint::MiddleProximal;
    }

    for (const auto& [from, to] : xr::Hand::kBones) {
        if (from == joint) {
            return to;
        }
    }

    return std::nullopt;
}

std::vector<math::Transform3D> TrackedHand3D::restModels(const Skeleton3D& skeleton) {
    const std::span<const Skeleton3D::Bone> bones = skeleton.getBones();
    std::vector<math::Transform3D> rest;
    rest.reserve(bones.size());
    for (const Skeleton3D::Bone& bone : bones) {
        rest.push_back(bone.parent ? rest[*bone.parent] * bone.rest : bone.rest);
    }

    return rest;
}

std::optional<math::Vec3> TrackedHand3D::restForward(const Skeleton3D& skeleton, std::span<const math::Transform3D> rest, std::size_t bone) {
    const std::span<const Skeleton3D::Bone> bones = skeleton.getBones();
    for (std::size_t child = bone + 1; child < bones.size(); ++child) {
        const math::Vec3 forward = rest[child].position - rest[bone].position;
        if (bones[child].parent == bone && !forward.isZero()) {
            return forward;
        }
    }

    return std::nullopt;
}

std::shared_ptr<TrackedHand3D> TrackedHand3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "hand", "bones", "up", "arm"});
    Settings value{.hand = description.at("hand").readName<xr::SessionClient::Handedness>()};
    const core::JsonReader bones = description.at("bones");
    bones.requireObject();
    for (const auto& [name, bone] : bones.getValue().items()) {
        const std::optional<Joint> joint = core::EnumNames<Joint>::fromName(name);
        if (!joint) {
            throw std::invalid_argument(std::format("The tracked hand names the joint \"{}\", which the hand skeleton of XR lacks.", name));
        }
        value.bones.insert_or_assign(*joint, bones.at(name).readText());
    }

    if (const std::optional<core::JsonReader> up = description.find("up")) {
        value.up = up->readVec3();
    }

    if (const std::optional<core::JsonReader> arm = description.find("arm")) {
        arm->requireObject({"upper", "middle", "pole"});
        Arm reached{.upper = arm->at("upper").readText(), .middle = arm->at("middle").readText()};
        if (const std::optional<core::JsonReader> pole = arm->find("pole")) {
            reached.pole = pole->readVec3();
        }
        value.arm = std::move(reached);
    }

    return std::make_shared<TrackedHand3D>(std::move(value));
}

} // namespace haylen::animation3d
