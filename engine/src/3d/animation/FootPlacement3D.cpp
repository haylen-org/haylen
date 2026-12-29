#include "haylen/3d/animation/FootPlacement3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <initializer_list>
#include <stdexcept>
#include <utility>

#include "haylen/3d/animation/ModifierPose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::animation3d {

FootPlacement3D::FootPlacement3D(Settings value) : settings(std::move(value)) {
    if (settings.legs.empty()) {
        throw std::invalid_argument("A placement of feet needs at least one leg.");
    }

    for (const float amount : {settings.height, settings.depth, settings.smoothing}) {
        if (!std::isfinite(amount) || amount < 0.0F) {
            throw std::invalid_argument("A placement of feet needs a height, a depth and a smoothing of at least zero.");
        }
    }

    for (const TwoBoneIk3D::Settings& leg : settings.legs) {
        TwoBoneIk3D::Settings limb = leg;
        limb.matchRotation = settings.alignToGround;
        feet.push_back({.leg = std::make_unique<TwoBoneIk3D>(std::move(limb))});
    }

    placed.resize(feet.size());
}

void FootPlacement3D::bind(const Skeleton3D& skeleton) {
    std::optional<std::size_t> found;
    if (!settings.hips.empty()) {
        found = skeleton.findBone(settings.hips);
        if (!found) {
            throw std::invalid_argument(std::format("The placement of feet names the hips \"{}\", which the skeleton lacks.", settings.hips));
        }
    }

    for (Foot& foot : feet) {
        foot.leg->bind(skeleton);
        foot.bone = *skeleton.findBone(foot.leg->getSettings().end);
    }

    hips = found;
    reset();
}

// The places of the feet come from the pose as the clips wrote it, before the hips drop, and each leg then reaches its foot from the hips as they dropped.
void FootPlacement3D::apply(ModifierPose3D& pose) {
    const float seconds = pose.getDeltaSeconds();
    const float share = !started || settings.smoothing <= 0.0F ? 1.0F : 1.0F - math::Math::exp(-seconds / settings.smoothing);
    float lowest = 0.0F;
    moving = false;
    for (std::size_t index = 0; index < feet.size(); ++index) {
        Foot& foot = feet[index];
        const math::Transform3D ankle = pose.getModelTransform(foot.bone);
        const Under under = findGround(pose, ankle.position);
        moving = moving || std::fabs(under.offset - foot.offset) > kRest || (under.normal - foot.normal).getLength() > kRest;
        foot.offset += (under.offset - foot.offset) * share;
        foot.normal = math::Vec3::lerp(foot.normal, under.normal, share).getNormalized();
        lowest = std::min(lowest, foot.offset);
        placed[index] = {.position = ankle.position + math::Vec3::up() * foot.offset, .rotation = math::Quat::between(math::Vec3::up(), foot.normal) * ankle.rotation, .scale = ankle.scale};
    }

    const float drop = -lowest;
    started = true;
    if (hips) {
        math::Transform3D lowered = pose.getModelTransform(*hips);
        lowered.position -= math::Vec3::up() * drop;
        pose.setModelTransform(*hips, lowered);
    }

    for (std::size_t index = 0; index < feet.size(); ++index) {
        feet[index].leg->setTarget({.transform = pose.getWorld() * placed[index]});
        feet[index].leg->apply(pose);
    }
}

// The ray runs down the up of the skeleton from the height above the ankle to the depth below it, and the hit returns to the space of the skeleton, whose plane at zero height is where the clips stand.
FootPlacement3D::Under FootPlacement3D::findGround(ModifierPose3D& pose, math::Vec3 ankle) const {
    const math::Transform3D& world = pose.getWorld();
    const math::Vec3 from = world.apply(ankle + math::Vec3::up() * settings.height);
    const math::Vec3 to = world.apply(ankle - math::Vec3::up() * settings.depth);
    const std::optional<Ground3D::Hit> hit = pose.castGround(math::Ray3D::between(from, to), settings.ground);
    if (!hit) {
        return {};
    }

    // A normal returns to the space of the skeleton by the scale itself, while a point returns by the inverse of the scale.
    const math::Vec3 normal = world.rotation.getInverse().rotate(hit->normal) * world.scale;
    return {.offset = world.applyInverse(hit->point).y, .normal = normal.isZero() ? math::Vec3::up() : normal.getNormalized()};
}

void FootPlacement3D::reset() {
    for (Foot& foot : feet) {
        foot.offset = 0.0F;
        foot.normal = math::Vec3::up();
    }

    started = false;
    moving = false;
}

void FootPlacement3D::save(std::vector<float>& values) const {
    values.clear();
    values.push_back(started ? 1.0F : 0.0F);
    for (const Foot& foot : feet) {
        values.insert(values.end(), {foot.offset, foot.normal.x, foot.normal.y, foot.normal.z});
    }
}

void FootPlacement3D::restore(std::span<const float> values) {
    if (values.size() != 1 + feet.size() * 4) {
        throw std::invalid_argument(std::format("The placement of feet keeps {} values for its feet, not {}.", 1 + feet.size() * 4, values.size()));
    }

    started = values[0] != 0.0F;
    moving = started;
    for (std::size_t index = 0; index < feet.size(); ++index) {
        const float* at = values.data() + 1 + index * 4;
        feet[index].offset = at[0];
        feet[index].normal = math::Vec3{at[1], at[2], at[3]}.getNormalized();
    }
}

std::shared_ptr<FootPlacement3D> FootPlacement3D::read(const core::JsonReader& description) {
    description.requireObject({"kind", "legs", "hips", "height", "depth", "smoothing", "alignToGround", "ground"});
    Settings value;
    const core::JsonReader legs = description.at("legs");
    legs.requireList();
    for (std::size_t index = 0; index < legs.size(); ++index) {
        const core::JsonReader leg = legs.item(index);
        leg.requireObject({"upper", "middle", "end", "pole"});
        value.legs.push_back(TwoBoneIk3D::readSettings(leg));
    }

    value.hips = description.readText("hips", "");
    value.height = description.readFloat("height", value.height);
    value.depth = description.readFloat("depth", value.depth);
    value.smoothing = description.readFloat("smoothing", value.smoothing);
    value.alignToGround = description.readBool("alignToGround", value.alignToGround);
    if (const std::optional<core::JsonReader> ground = description.find("ground")) {
        ground->requireList();
        for (std::size_t index = 0; index < ground->size(); ++index) {
            value.ground.push_back(ground->item(index).readText());
        }
    }

    return std::make_shared<FootPlacement3D>(std::move(value));
}

} // namespace haylen::animation3d
