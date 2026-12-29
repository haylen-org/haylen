#include "haylen/3d/animation/FabrikIk3D.hpp"

#include <cmath>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation3d {

FabrikIk3D::FabrikIk3D(Settings value) : settings(std::move(value)) {
    if (settings.iterations == 0 || settings.iterations > BoneChain3D::kMaxIterations) {
        throw std::invalid_argument(std::format("A chain of forward and backward reaching needs from 1 to {} iterations.", BoneChain3D::kMaxIterations));
    }

    if (!std::isfinite(settings.tolerance) || settings.tolerance <= 0.0F) {
        throw std::invalid_argument("A chain of forward and backward reaching needs a tolerance above zero meters.");
    }

    BoneChain3D::requirePole(settings.pole);
}

void FabrikIk3D::bind(const Skeleton3D& skeleton) {
    settings.chain.bind(skeleton);
    points.resize(settings.chain.getBones().size());
    lengths.resize(points.size() - 1);
}

void FabrikIk3D::apply(ModifierPose3D& pose) {
    const math::Vec3 goal = pose.resolve(getTarget()).position;
    if (!settings.pole.isZero()) {
        settings.chain.bendTowardPole(pose, goal, settings.pole);
    }

    const std::span<const std::size_t> bones = settings.chain.getBones();
    for (std::size_t index = 0; index < bones.size(); ++index) {
        points[index] = pose.getModelTransform(bones[index]).position;
    }

    for (std::size_t index = 0; index < lengths.size(); ++index) {
        lengths[index] = (points[index + 1] - points[index]).getLength();
    }

    reach(goal);
    settings.chain.aim(pose, points);
}

// A target beyond the reach of the chain stretches it straight toward the target, and a target within it takes passes from the tip and back from the root until the tip lies within the tolerance.
void FabrikIk3D::reach(math::Vec3 goal) {
    const math::Vec3 root = points.front();
    float total = 0.0F;
    for (const float length : lengths) {
        total += length;
    }

    if ((goal - root).getLength() >= total) {
        for (std::size_t index = 0; index < lengths.size(); ++index) {
            points[index + 1] = place(points[index], goal, lengths[index]);
        }
        return;
    }

    for (std::size_t pass = 0; pass < settings.iterations && (points.back() - goal).getLength() > settings.tolerance; ++pass) {
        points.back() = goal;
        for (std::size_t index = lengths.size(); index-- > 0;) {
            points[index] = place(points[index + 1], points[index], lengths[index]);
        }

        points.front() = root;
        for (std::size_t index = 0; index < lengths.size(); ++index) {
            points[index + 1] = place(points[index], points[index + 1], lengths[index]);
        }
    }
}

// Two points in one place give no direction, so the next point goes up from the first.
math::Vec3 FabrikIk3D::place(math::Vec3 from, math::Vec3 toward, float length) {
    const math::Vec3 direction = toward - from;
    return from + (direction.getLength() > 1e-6F ? direction.getNormalized() : math::Vec3::up()) * length;
}

std::shared_ptr<FabrikIk3D> FabrikIk3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "root", "tip", "iterations", "tolerance", "pole"});
    Settings value{.chain = BoneChain3D::read(description)};
    value.iterations = description.readWhole<std::size_t>("iterations", value.iterations);
    value.tolerance = description.readFloat("tolerance", value.tolerance);
    value.pole = BoneChain3D::readPole(description);
    return std::make_shared<FabrikIk3D>(std::move(value));
}

} // namespace haylen::animation3d
