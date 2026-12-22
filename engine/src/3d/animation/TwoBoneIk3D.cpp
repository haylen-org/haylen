#include "haylen/3d/animation/TwoBoneIk3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::animation3d {

TwoBoneIk3D::TwoBoneIk3D(Settings value) : settings(std::move(value)) {
    if (!settings.pole.isFinite()) {
        throw std::invalid_argument("The pole of a limb of two bones needs a finite direction.");
    }
}

void TwoBoneIk3D::bind(const Skeleton3D& skeleton) {
    const std::array<const std::string*, 3> names{&settings.upper, &settings.middle, &settings.end};
    std::array<std::size_t, 3> found{};
    for (std::size_t index = 0; index < names.size(); ++index) {
        const std::optional<std::size_t> bone = skeleton.findBone(*names[index]);
        if (!bone) {
            throw std::invalid_argument(std::format("The limb of two bones names the bone \"{}\", which the skeleton lacks.", *names[index]));
        }
        found[index] = *bone;
    }

    if (skeleton.getBones()[found[1]].parent != found[0] || skeleton.getBones()[found[2]].parent != found[1]) {
        throw std::invalid_argument(std::format("The limb of two bones needs \"{}\" as the parent of \"{}\" and \"{}\" as the parent of \"{}\".", settings.upper, settings.middle, settings.middle, settings.end));
    }

    upper = found[0];
    middle = found[1];
    end = found[2];
}

// The middle joint first opens or closes to the angle that puts the end at the distance of the target by the law of cosines, then the upper bone turns the end onto the target and the limb turns around that line toward the pole.
void TwoBoneIk3D::apply(ModifierPose3D& pose) {
    const math::Transform3D target = pose.resolve(getTarget());
    const math::Vec3 root = pose.getModel(upper).position;
    const math::Vec3 joint = pose.getModel(middle).position;
    const math::Vec3 tip = pose.getModel(end).position;
    const float upperLength = (joint - root).getLength();
    const float lowerLength = (tip - joint).getLength();
    const math::Vec3 line = target.position - root;
    const float reach = upperLength + lowerLength;
    if (upperLength <= reach * 1e-4F || lowerLength <= reach * 1e-4F || line.getLength() <= reach * 1e-4F) {
        return;
    }

    const float distance = std::clamp(line.getLength(), std::fabs(upperLength - lowerLength) + reach * 1e-4F, reach * (1.0F - 1e-4F));
    const math::Vec3 back = (root - joint).getNormalized();
    const math::Vec3 forth = (tip - joint).getNormalized();
    const float current = math::Math::acos(std::clamp(math::Vec3::dot(back, forth), -1.0F, 1.0F));
    const float wanted = math::Math::acos(std::clamp((upperLength * upperLength + lowerLength * lowerLength - distance * distance) / (2.0F * upperLength * lowerLength), -1.0F, 1.0F));

    math::Vec3 bend = math::Vec3::cross(joint - root, tip - joint);
    if (bend.getLength() <= reach * reach * 1e-6F) {
        const math::Vec3 side = settings.pole.isZero() ? (std::fabs(line.getNormalized().y) < 0.9F ? math::Vec3::up() : math::Vec3::right()) : settings.pole;
        bend = math::Vec3::cross(line, side);
    }
    if (!bend.isZero()) {
        pose.rotateModel(middle, math::Quat::fromAxisAngle(bend, current - wanted));
    }

    const math::Vec3 reached = pose.getModel(end).position - root;
    pose.rotateModel(upper, math::Quat::between(reached, line));
    if (!settings.pole.isZero()) {
        turnToPole(pose, line);
    }

    if (settings.matchRotation) {
        math::Transform3D held = pose.getModel(end);
        held.rotation = target.rotation;
        pose.setModel(end, held);
    }
}

void TwoBoneIk3D::turnToPole(ModifierPose3D& pose, math::Vec3 line) const {
    const math::Vec3 axis = line.getNormalized();
    const math::Vec3 joint = pose.getModel(middle).position - pose.getModel(upper).position;
    const math::Vec3 bent = joint - axis * math::Vec3::dot(joint, axis);
    const math::Vec3 wanted = settings.pole - axis * math::Vec3::dot(settings.pole, axis);
    if (bent.getLength() <= 1e-6F || wanted.getLength() <= 1e-6F) {
        return;
    }

    pose.rotateModel(upper, math::Quat::between(bent, wanted));
}

std::shared_ptr<TwoBoneIk3D> TwoBoneIk3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "upper", "middle", "end", "pole", "matchRotation"});
    return std::make_shared<TwoBoneIk3D>(readSettings(description));
}

TwoBoneIk3D::Settings TwoBoneIk3D::readSettings(const core::JsonReader& description) {
    Settings value{.upper = description.at("upper").readText(), .middle = description.at("middle").readText(), .end = description.at("end").readText()};
    if (const std::optional<core::JsonReader> pole = description.find("pole")) {
        value.pole = pole->readVec3();
    }

    value.matchRotation = description.readBool("matchRotation", false);
    return value;
}

} // namespace haylen::animation3d
