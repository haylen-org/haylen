#include "haylen/3d/animation/CcdIk3D.hpp"

#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

CcdIk3D::CcdIk3D(Settings value) : settings(std::move(value)) {
    if (settings.iterations == 0 || settings.iterations > BoneChain3D::kMaxIterations) {
        throw std::invalid_argument(std::format("A chain of cyclic coordinate descent needs from 1 to {} iterations.", BoneChain3D::kMaxIterations));
    }

    if (!std::isfinite(settings.tolerance) || settings.tolerance <= 0.0F) {
        throw std::invalid_argument("A chain of cyclic coordinate descent needs a tolerance above zero meters.");
    }

    BoneChain3D::requirePole(settings.pole);
}

void CcdIk3D::bind(const Skeleton3D& skeleton) {
    settings.chain.bind(skeleton);
    settings.limits.bind(skeleton, settings.chain);
}

void CcdIk3D::apply(ModifierPose3D& pose) {
    const math::Vec3 goal = pose.resolve(getTarget()).position;
    const std::span<const std::size_t> bones = settings.chain.getBones();
    const std::size_t tip = bones.back();
    if (!settings.pole.isZero()) {
        settings.chain.bendTowardPole(pose, goal, settings.pole);
        settings.limits.clamp(pose, settings.chain);
    }

    for (std::size_t pass = 0; pass < settings.iterations; ++pass) {
        if ((pose.getModelTransform(tip).position - goal).getLength() <= settings.tolerance) {
            return;
        }

        for (std::size_t index = bones.size() - 1; index-- > 0;) {
            const std::size_t bone = bones[index];
            const math::Vec3 joint = pose.getModelTransform(bone).position;
            const math::Vec3 toTip = pose.getModelTransform(tip).position - joint;
            const math::Vec3 toTarget = goal - joint;
            if (toTip.getLength() <= 1e-6F || toTarget.getLength() <= 1e-6F) {
                continue;
            }

            pose.rotateModel(bone, math::Quat::between(toTip, toTarget));
            settings.limits.clamp(pose, index, bone);
        }
    }
}

std::shared_ptr<CcdIk3D> CcdIk3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "root", "tip", "iterations", "tolerance", "pole", "limits"});
    Settings value{.chain = BoneChain3D::read(description)};
    value.iterations = description.readWhole<std::size_t>("iterations", value.iterations);
    value.tolerance = description.readFloat("tolerance", value.tolerance);
    value.pole = BoneChain3D::readPole(description);
    value.limits = ChainLimits3D::read(description);

    return std::make_shared<CcdIk3D>(std::move(value));
}

} // namespace haylen::animation3d
