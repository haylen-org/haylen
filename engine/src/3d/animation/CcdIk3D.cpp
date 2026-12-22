#include "haylen/3d/animation/CcdIk3D.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

CcdIk3D::CcdIk3D(Settings value) : settings(std::move(value)) {
    if (settings.iterations == 0) {
        throw std::invalid_argument("A chain of cyclic coordinate descent needs at least one iteration.");
    }

    if (!std::isfinite(settings.tolerance) || settings.tolerance <= 0.0F) {
        throw std::invalid_argument("A chain of cyclic coordinate descent needs a tolerance above zero meters.");
    }
}

// A joint turns around the direction toward the next bone of the chain, so its twist is the turn of the bone around its own length.
void CcdIk3D::bind(const Skeleton3D& skeleton) {
    settings.chain.bind(skeleton);
    const std::span<const std::size_t> bones = settings.chain.getBones();
    for (const auto& [name, limit] : settings.limits) {
        const std::optional<std::size_t> bone = skeleton.findBone(name);
        if (!bone || std::ranges::find(bones.begin(), bones.end() - 1, *bone) == bones.end() - 1) {
            throw std::invalid_argument(std::format("The chain from \"{}\" to \"{}\" limits the bone \"{}\", which is no joint above its tip.", settings.chain.getRoot(), settings.chain.getTip(), name));
        }
    }

    joints.assign(bones.size(), {});
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        const Skeleton3D::Bone& bone = skeleton.getBones()[bones[index]];
        const math::Vec3 next = skeleton.getBones()[bones[index + 1]].rest.position;
        const auto limit = settings.limits.find(bone.name);
        joints[index] = {.limit = limit == settings.limits.end() ? std::nullopt : std::optional<JointLimit3D>(limit->second), .rest = bone.rest.rotation, .axis = next.isZero() ? math::Vec3::up() : next.getNormalized()};
    }
}

void CcdIk3D::apply(ModifierPose3D& pose) {
    const math::Vec3 target = pose.resolve(getTarget()).position;
    const std::span<const std::size_t> bones = settings.chain.getBones();
    const std::size_t tip = bones.back();
    for (std::size_t pass = 0; pass < settings.iterations; ++pass) {
        if ((pose.getModel(tip).position - target).getLength() <= settings.tolerance) {
            return;
        }

        for (std::size_t index = bones.size() - 1; index-- > 0;) {
            const std::size_t bone = bones[index];
            const math::Vec3 joint = pose.getModel(bone).position;
            const math::Vec3 toTip = pose.getModel(tip).position - joint;
            const math::Vec3 toTarget = target - joint;
            if (toTip.getLength() <= 1e-6F || toTarget.getLength() <= 1e-6F) {
                continue;
            }

            pose.rotateModel(bone, math::Quat::between(toTip, toTarget));
            const Joint& limited = joints[index];
            if (limited.limit) {
                math::Transform3D local = pose.getLocal(bone);
                local.rotation = limited.limit->clamp(local.rotation, limited.rest, limited.axis);
                pose.setLocal(bone, local);
            }
        }
    }
}

std::shared_ptr<CcdIk3D> CcdIk3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "root", "tip", "iterations", "tolerance", "limits"});
    Settings value{.chain = BoneChain3D::read(description)};
    value.iterations = description.readWhole<std::size_t>("iterations", value.iterations);
    value.tolerance = description.readFloat("tolerance", value.tolerance);
    if (const std::optional<core::JsonReader> limits = description.find("limits")) {
        limits->requireObject();
        for (const auto& [name, limit] : limits->getValue().items()) {
            value.limits.insert_or_assign(name, JointLimit3D::read(limits->at(name)));
        }
    }

    return std::make_shared<CcdIk3D>(std::move(value));
}

} // namespace haylen::animation3d
