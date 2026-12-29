#include "haylen/3d/animation/CopyTransform3D.hpp"

#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

CopyTransform3D::CopyTransform3D(Settings value) : settings(std::move(value)) {}

void CopyTransform3D::bind(const Skeleton3D& skeleton) {
    const std::optional<std::size_t> found = skeleton.findBone(settings.bone);
    if (!found) {
        throw std::invalid_argument(std::format("The copy of a transform names the bone \"{}\", which the skeleton lacks.", settings.bone));
    }

    std::optional<std::size_t> copied;
    if (!settings.source.empty()) {
        copied = skeleton.findBone(settings.source);
        if (!copied) {
            throw std::invalid_argument(std::format("The copy of a transform names the source \"{}\", which the skeleton lacks.", settings.source));
        }
    }

    bone = *found;
    source = copied;
}

// A scale that mirrors y or z holds a part of the turn that shows, so both sides fold theirs into the rotation before one takes it from the other.
void CopyTransform3D::apply(ModifierPose3D& pose) {
    const math::Transform3D from = (source ? pose.getModelTransform(*source) : pose.resolve(getTarget())).foldMirrors();
    math::Transform3D copy = pose.getModelTransform(bone).foldMirrors();
    if (settings.position) {
        copy.position = from.position;
    }
    if (settings.rotation) {
        copy.rotation = from.rotation;
    }
    if (settings.scale) {
        copy.scale = from.scale;
    }

    pose.setModelTransform(bone, copy);
}

std::shared_ptr<CopyTransform3D> CopyTransform3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "bone", "source", "position", "rotation", "scale"});
    return std::make_shared<CopyTransform3D>(Settings{
        .bone = description.at("bone").readText(),
        .source = description.readText("source", ""),
        .position = description.readBool("position", true),
        .rotation = description.readBool("rotation", true),
        .scale = description.readBool("scale", false),
    });
}

} // namespace haylen::animation3d
