#include "haylen/3d/animation/TrackedFace3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/animation/SkeletonRest3D.hpp"
#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

TrackedFace3D::TrackedFace3D(Settings value) : settings(std::move(value)) {
    if (settings.drives.empty() && settings.head.empty()) {
        throw std::invalid_argument("A tracked face needs a drive of a bone or the bone of the head.");
    }

    for (const Drive& drive : settings.drives) {
        const bool finite = drive.axis.isFinite() && std::isfinite(drive.angle) && drive.offset.isFinite();
        if (!finite || drive.axis.isZero()) {
            throw std::invalid_argument(std::format("The drive of the bone \"{}\" of a tracked face needs an axis with a direction, and an axis, an angle and an offset of finite numbers.", drive.bone));
        }
    }

    if (!settings.forward.isFinite() || !settings.up.isFinite() || math::Vec3::cross(settings.forward, settings.up).isZero()) {
        throw std::invalid_argument("A tracked face needs a forward direction and an up direction of finite numbers that do not run along each other.");
    }

    if (!(settings.minConfidence >= 0.0F && settings.minConfidence <= 1.0F)) {
        throw std::invalid_argument(std::format("The lowest confidence of a tracked face is from 0 to 1, while it was given {}.", settings.minConfidence));
    }
}

void TrackedFace3D::bind(const Skeleton3D& skeleton) {
    const SkeletonRest3D rest(skeleton);
    std::vector<Mapped> found;
    found.reserve(settings.drives.size());
    for (const Drive& drive : settings.drives) {
        const std::size_t bone = requireBone(skeleton, drive.bone);
        const std::optional<std::size_t> parent = skeleton.getBones()[bone].parent;
        const math::Transform3D inward = parent ? rest.getModel(*parent).getInverse() : math::Transform3D{};
        const math::Vec3 offset = inward.apply(drive.offset) - inward.apply({});
        found.push_back({.expression = drive.expression, .bone = bone, .axis = inward.rotation.rotate(drive.axis), .angle = drive.angle, .offset = offset});
    }

    std::optional<Head> turned;
    if (!settings.head.empty()) {
        const std::size_t bone = requireBone(skeleton, settings.head);
        turned = Head{.bone = bone, .offset = math::Quat::lookRotation(settings.forward, settings.up).getInverse() * rest.getModel(bone).rotation};
    }

    mapped = std::move(found);
    head = turned;
}

// The bones of the drives move in the spaces of their parents, so they follow the head, whichever of them turns first.
void TrackedFace3D::apply(ModifierPose3D& pose) {
    const xr::Face* face = pose.findFace();
    if (face == nullptr) {
        return;
    }

    if (head && face->location.tracked) {
        math::Transform3D model = pose.getModel(head->bone);
        model.rotation = (pose.resolve(getTarget()).rotation * face->location.pose.orientation * head->offset).getNormalized();
        pose.setModel(head->bone, model);
    }

    for (const Mapped& drive : mapped) {
        const float weight = face->getWeight(drive.expression);
        if (weight == 0.0F || face->getConfidence(drive.expression) < settings.minConfidence) {
            continue;
        }

        math::Transform3D local = pose.getLocal(drive.bone);
        local.rotation = (math::Quat::fromAxisAngle(drive.axis, drive.angle * weight) * local.rotation).getNormalized();
        local.position += drive.offset * weight;
        pose.setLocal(drive.bone, local);
    }
}

std::shared_ptr<TrackedFace3D> TrackedFace3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "drives", "head", "forward", "up", "minConfidence"});
    Settings value;
    if (const std::optional<core::JsonReader> drives = description.find("drives")) {
        drives->requireList();
        for (std::size_t index = 0; index < drives->size(); ++index) {
            value.drives.push_back(readDrive(drives->item(index)));
        }
    }

    value.head = description.readText("head", "");
    description.readInto("forward", value.forward);
    description.readInto("up", value.up);
    value.minConfidence = description.readFloat("minConfidence", value.minConfidence);
    return std::make_shared<TrackedFace3D>(std::move(value));
}

TrackedFace3D::Drive TrackedFace3D::readDrive(const core::JsonReader& description) {
    description.requireObject({"expression", "bone", "axis", "angle", "offset"});
    Drive drive{.expression = description.at("expression").readName<xr::Face::Expression>(), .bone = description.at("bone").readText()};
    description.readInto("axis", drive.axis);
    drive.angle = description.readFloat("angle", drive.angle);
    description.readInto("offset", drive.offset);
    return drive;
}

std::size_t TrackedFace3D::requireBone(const Skeleton3D& skeleton, const std::string& name) {
    const std::optional<std::size_t> bone = skeleton.findBone(name);
    if (!bone) {
        throw std::invalid_argument(std::format("The tracked face names the bone \"{}\", which the skeleton lacks.", name));
    }

    return *bone;
}

} // namespace haylen::animation3d
