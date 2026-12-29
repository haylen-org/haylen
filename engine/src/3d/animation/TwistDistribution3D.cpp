#include "haylen/3d/animation/TwistDistribution3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::animation3d {

TwistDistribution3D::TwistDistribution3D(Settings value) : settings(std::move(value)) {
    if (settings.bones.empty()) {
        throw std::invalid_argument("A distribution of twist needs at least one bone that twists.");
    }

    if (!settings.shares.empty() && settings.shares.size() != settings.bones.size()) {
        throw std::invalid_argument(std::format("A distribution of twist over {} bones needs {} shares, one for each bone.", settings.bones.size(), settings.bones.size()));
    }

    for (const float share : settings.shares) {
        if (!std::isfinite(share)) {
            throw std::invalid_argument("A distribution of twist needs finite shares.");
        }
    }
}

void TwistDistribution3D::bind(const Skeleton3D& skeleton) {
    const std::optional<std::size_t> from = skeleton.findBone(settings.source);
    if (!from) {
        throw std::invalid_argument(std::format("The distribution of twist names the source \"{}\", which the skeleton lacks.", settings.source));
    }

    std::vector<Twisted> found;
    const float count = static_cast<float>(settings.bones.size());
    for (std::size_t index = 0; index < settings.bones.size(); ++index) {
        const std::optional<std::size_t> bone = skeleton.findBone(settings.bones[index]);
        if (!bone) {
            throw std::invalid_argument(std::format("The distribution of twist names the bone \"{}\", which the skeleton lacks.", settings.bones[index]));
        }

        const float share = settings.shares.empty() ? static_cast<float>(index + 1) / (count + 1.0F) : settings.shares[index];
        found.push_back({.bone = *bone, .share = share, .axis = lengthAxis(skeleton, *bone)});
    }

    source = *from;
    sourceAxis = lengthAxis(skeleton, source);
    twisted = std::move(found);
}

void TwistDistribution3D::apply(ModifierPose3D& pose) {
    const math::Transform3D rest = pose.getSkeleton().getBones()[source].rest;
    const math::Transform3D local = pose.getTransform(source);
    const float angle = (rest.rotation.getInverse() * local.rotation).getTwistAngle(sourceAxis);

    float given = 0.0F;
    for (const Twisted& bone : twisted) {
        math::Transform3D turned = pose.getTransform(bone.bone);
        turned.rotation = (turned.rotation * math::Quat::fromAxisAngle(bone.axis, angle * bone.share)).getNormalized();
        pose.setTransform(bone.bone, turned);
        given = std::max(given, bone.share);
    }

    if (settings.unwindSource) {
        math::Transform3D unwound = local;
        unwound.rotation = (local.rotation * math::Quat::fromAxisAngle(sourceAxis, -angle * given)).getNormalized();
        pose.setTransform(source, unwound);
    }
}

math::Vec3 TwistDistribution3D::lengthAxis(const Skeleton3D& skeleton, std::size_t bone) {
    const math::Transform3D& rest = skeleton.getBones()[bone].rest;
    if (rest.position.isZero()) {
        return math::Vec3::up();
    }

    return rest.rotation.getInverse().rotate(rest.position.getNormalized());
}

std::shared_ptr<TwistDistribution3D> TwistDistribution3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "source", "bones", "shares", "unwindSource"});
    Settings value{.source = description.at("source").readText()};
    const core::JsonReader bones = description.at("bones");
    bones.requireList();
    for (std::size_t index = 0; index < bones.size(); ++index) {
        value.bones.push_back(bones.item(index).readText());
    }

    if (const std::optional<core::JsonReader> shares = description.find("shares")) {
        shares->requireList();
        for (std::size_t index = 0; index < shares->size(); ++index) {
            value.shares.push_back(shares->item(index).readFloat());
        }
    }

    value.unwindSource = description.readBool("unwindSource", false);
    return std::make_shared<TwistDistribution3D>(std::move(value));
}

} // namespace haylen::animation3d
