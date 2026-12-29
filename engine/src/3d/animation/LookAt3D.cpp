#include "haylen/3d/animation/LookAt3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/AngleLimit.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::animation3d {

LookAt3D::LookAt3D(Settings value) : settings(std::move(value)) {
    if (settings.bones.empty()) {
        throw std::invalid_argument("A look at a target needs at least one bone that turns.");
    }

    if (settings.forward.isZero() || !settings.forward.isFinite()) {
        throw std::invalid_argument("A look at a target needs a forward direction with a finite length above zero.");
    }

    if (!math::AngleLimit::halfTurn().holds(settings.maxAngle)) {
        throw std::invalid_argument("A look at a target needs a largest angle from 0 to pi.");
    }
}

// The axis of the source in its own space comes from its turn in the space of the skeleton in the rest pose, so a forward of the whole character names it on any skeleton.
void LookAt3D::bind(const Skeleton3D& skeleton) {
    std::vector<std::size_t> found;
    for (const std::string& name : settings.bones) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone) {
            throw std::invalid_argument(std::format("The look at a target names the bone \"{}\", which the skeleton lacks.", name));
        }

        if (!found.empty() && (*bone == found.back() || !hangsUnder(skeleton, *bone, found.back()))) {
            throw std::invalid_argument(std::format("The look at a target needs the bone \"{}\" below the bone before it in its list.", name));
        }
        found.push_back(*bone);
    }

    const std::string& sourceName = settings.source.empty() ? settings.bones.back() : settings.source;
    const std::optional<std::size_t> sourceBone = skeleton.findBone(sourceName);
    if (!sourceBone || !hangsUnder(skeleton, *sourceBone, found.back())) {
        throw std::invalid_argument(std::format("The look at a target needs its source \"{}\" in the skeleton, at or below its last bone.", sourceName));
    }

    math::Quat rest = math::Quat::identity();
    for (std::optional<std::size_t> bone = sourceBone; bone; bone = skeleton.getBones()[*bone].parent) {
        rest = skeleton.getBones()[*bone].rest.rotation * rest;
    }

    chain = std::move(found);
    source = *sourceBone;
    axis = rest.getInverse().rotate(settings.forward.getNormalized());
}

// The direction to reach is fixed once from where the source points and where the target lies, within the largest angle, and each bone takes its share of the turn that is left toward it.
void LookAt3D::apply(ModifierPose3D& pose) {
    const math::Vec3 goal = pose.resolve(getTarget()).position;
    const math::Transform3D start = pose.getModelTransform(source);
    const math::Vec3 toTarget = goal - start.position;
    if (toTarget.getLength() <= 1e-6F) {
        return;
    }

    const math::Vec3 pointing = start.rotation.rotate(axis);
    math::Quat whole = math::Quat::between(pointing, toTarget);
    const float angle = whole.getAngle();
    if (angle > settings.maxAngle) {
        whole = math::Quat::slerp(math::Quat::identity(), whole, settings.maxAngle / angle);
    }

    const math::Vec3 wanted = whole.rotate(pointing);
    for (std::size_t index = 0; index < chain.size(); ++index) {
        const math::Vec3 now = pose.getModelTransform(source).rotation.rotate(axis);
        const float share = 1.0F / static_cast<float>(chain.size() - index);
        pose.rotateModel(chain[index], math::Quat::slerp(math::Quat::identity(), math::Quat::between(now, wanted), share));
    }
}

bool LookAt3D::hangsUnder(const Skeleton3D& skeleton, std::size_t bone, std::size_t above) {
    for (std::optional<std::size_t> at = bone; at; at = skeleton.getBones()[*at].parent) {
        if (*at == above) {
            return true;
        }
    }

    return false;
}

std::shared_ptr<LookAt3D> LookAt3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "bones", "source", "forward", "maxAngle"});
    Settings value;
    const core::JsonReader bones = description.at("bones");
    bones.requireList();
    for (std::size_t index = 0; index < bones.size(); ++index) {
        value.bones.push_back(bones.item(index).readText());
    }

    value.source = description.readText("source", "");
    if (const std::optional<core::JsonReader> forward = description.find("forward")) {
        value.forward = forward->readVec3();
    }

    if (const std::optional<core::JsonReader> maxAngle = description.find("maxAngle")) {
        value.maxAngle = maxAngle->readFloat(0.0F, math::AngleLimit::halfTurn().getWritten());
    }

    return std::make_shared<LookAt3D>(std::move(value));
}

} // namespace haylen::animation3d
