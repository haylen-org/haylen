#include "haylen/3d/animation/JacobianIk3D.hpp"

#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::animation3d {

JacobianIk3D::JacobianIk3D(Settings value) : settings(std::move(value)) {
    if (settings.iterations == 0 || settings.iterations > BoneChain3D::kMaxIterations) {
        throw std::invalid_argument(std::format("A chain of damped least squares needs from 1 to {} iterations.", BoneChain3D::kMaxIterations));
    }

    if (!std::isfinite(settings.tolerance) || settings.tolerance <= 0.0F) {
        throw std::invalid_argument("A chain of damped least squares needs a tolerance above zero meters.");
    }

    if (!std::isfinite(settings.damping) || settings.damping < kMinDamping) {
        throw std::invalid_argument("A chain of damped least squares needs a damping of at least 0.01 meters.");
    }

    BoneChain3D::requirePole(settings.pole);
}

void JacobianIk3D::bind(const Skeleton3D& skeleton) {
    settings.chain.bind(skeleton);
    settings.limits.bind(skeleton, settings.chain);
}

void JacobianIk3D::apply(ModifierPose3D& pose) {
    const math::Vec3 goal = pose.resolve(getTarget()).position;
    const std::size_t tip = settings.chain.getBones().back();
    if (!settings.pole.isZero()) {
        settings.chain.bendTowardPole(pose, goal, settings.pole);
        settings.limits.clamp(pose, settings.chain);
    }

    for (std::size_t pass = 0; pass < settings.iterations; ++pass) {
        const math::Vec3 error = goal - pose.getModelTransform(tip).position;
        if (error.getLength() <= settings.tolerance) {
            return;
        }

        step(pose, error);
    }
}

// Every joint turns freely around the three axes, so the column of the Jacobian for an axis is the cross product of the axis with the arm from the joint to the tip, and the product of the Jacobian with its transpose sums the matrices of the arms. The turn of a joint is then the cross product of its arm with the damped solution, applied from the joint above the tip up to the root, so each turn acts in the frame it was measured in.
void JacobianIk3D::step(ModifierPose3D& pose, math::Vec3 error) {
    const std::span<const std::size_t> bones = settings.chain.getBones();
    const math::Vec3 tip = pose.getModelTransform(bones.back()).position;
    const float damping = settings.damping * settings.damping;
    math::Vec3 x{damping, 0.0F, 0.0F};
    math::Vec3 y{0.0F, damping, 0.0F};
    math::Vec3 z{0.0F, 0.0F, damping};
    for (std::size_t index = 0; index + 1 < bones.size(); ++index) {
        const math::Vec3 arm = tip - pose.getModelTransform(bones[index]).position;
        const float reach = arm.getLengthSquared();
        x += math::Vec3{reach, 0.0F, 0.0F} - arm * arm.x;
        y += math::Vec3{0.0F, reach, 0.0F} - arm * arm.y;
        z += math::Vec3{0.0F, 0.0F, reach} - arm * arm.z;
    }

    const math::Mat3 system = math::Mat3::fromColumns(x, y, z);
    const math::Vec3 solution = system.getInverse() * error;
    for (std::size_t index = bones.size() - 1; index-- > 0;) {
        const std::size_t bone = bones[index];
        const math::Vec3 turn = math::Vec3::cross(tip - pose.getModelTransform(bone).position, solution);
        const float angle = turn.getLength();
        if (angle > 1e-7F) {
            pose.rotateModel(bone, math::Quat::fromAxisAngle(turn / angle, angle));
            settings.limits.clamp(pose, index, bone);
        }
    }
}

std::shared_ptr<JacobianIk3D> JacobianIk3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "root", "tip", "iterations", "tolerance", "damping", "pole", "limits"});
    Settings value{.chain = BoneChain3D::read(description)};
    value.iterations = description.readWhole<std::size_t>("iterations", value.iterations);
    value.tolerance = description.readFloat("tolerance", value.tolerance);
    value.damping = description.readFloat("damping", value.damping);
    value.pole = BoneChain3D::readPole(description);
    value.limits = ChainLimits3D::read(description);
    return std::make_shared<JacobianIk3D>(std::move(value));
}

} // namespace haylen::animation3d
