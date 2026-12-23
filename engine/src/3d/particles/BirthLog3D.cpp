#include "3d/particles/BirthLog3D.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::particles3d {

void BirthLog3D::advance(float deltaSeconds, const Motion& motion) {
    const double before = now;
    now += deltaSeconds;
    longestStep = std::max(longestStep, deltaSeconds);
    if (!lasting) {
        std::erase_if(groups, [before](const Group& group) { return before > group.last + group.birth.lifetime; });
    }

    for (Group& group : groups) {
        take(group, motion);
    }

    // A log that emptied starts its clock again, so the moments keep their precision for as long as an app runs.
    if (groups.empty()) {
        now = 0.0;
        longestStep = deltaSeconds;
    }
}

void BirthLog3D::take(Group& group, const Motion& motion) noexcept {
    group.lowestGravity = math::Vec3::min(group.lowestGravity, motion.gravity);
    group.highestGravity = math::Vec3::max(group.highestGravity, motion.gravity);
    group.acceleration = std::max(group.acceleration, motion.acceleration);
    group.carried = std::max(group.carried, motion.carried);
    group.damping = std::min(group.damping, motion.damping);
    group.gain = std::max(group.gain, motion.gain);
}

void BirthLog3D::add(const Birth& birth, std::size_t count, const Motion& motion) {
    if (count == 0) {
        return;
    }

    total += count;
    if (groups.empty() || now - groups.back().first > static_cast<double>(birth.lifetime) * kShare) {
        groups.push_back({.birth = birth, .first = now, .last = now, .count = count, .through = total, .loose = lasting, .damping = motion.damping, .gain = motion.gain});
        take(groups.back(), motion);
        return;
    }

    Group& group = groups.back();
    group.last = now;
    group.count += count;
    group.through = total;
    group.loose = group.loose || lasting;
    group.birth.box = group.birth.box.merged(birth.box);
    group.birth.speed = std::max(group.birth.speed, birth.speed);
    group.birth.lifetime = std::max(group.birth.lifetime, birth.lifetime);
    group.birth.extent = std::max(group.birth.extent, birth.extent);
    group.birth.stretch = std::max(group.birth.stretch, birth.stretch);
    take(group, motion);
}

void BirthLog3D::clear() noexcept {
    groups.clear();
}

void BirthLog3D::setLasting(bool value) noexcept {
    for (Group& group : groups) {
        group.loose = group.loose || value;
        group.last = lasting ? now : group.last;
    }

    lasting = value;
}

bool BirthLog3D::hasLoose() const noexcept {
    return std::ranges::any_of(groups, &Group::loose);
}

void BirthLog3D::settle(std::uint64_t noted, std::size_t live) {
    if (!lasting) {
        return;
    }

    std::size_t counted = 0;
    for (const Group& group : groups) {
        counted += group.through <= noted ? group.count : 0;
    }

    std::size_t excess = counted - std::min(counted, live);
    for (Group& group : groups) {
        const std::size_t ended = std::min(excess, group.count);
        group.count -= ended;
        excess -= ended;
    }

    std::erase_if(groups, [](const Group& group) { return group.count == 0; });
}

void BirthLog3D::shiftOrigin(const math::DVec3& offset) noexcept {
    for (Group& group : groups) {
        group.birth.box = {offset.rebase(group.birth.box.min), offset.rebase(group.birth.box.max)};
    }
}

std::size_t BirthLog3D::getCount(std::size_t room) const noexcept {
    std::size_t count = 0;
    for (const Group& group : groups) {
        count = std::min(count + group.count, room);
    }

    return count;
}

// The seconds that the oldest particle of the group moved for, where a particle still moves in the step that ends it.
float BirthLog3D::getAge(const Group& group) const noexcept {
    return std::min(static_cast<float>(now - group.first), group.birth.lifetime) + longestStep;
}

// A wind keeps giving the particles its speed, so the damping never bounds what it adds.
float BirthLog3D::getSpeed(const Group& group) const noexcept {
    const float age = getAge(group);
    const float gravity = math::Vec3::max(group.highestGravity, group.lowestGravity * -1.0F).getLength();
    const float acceleration = group.acceleration + gravity;
    if (group.damping > 0.0F) {
        return (group.birth.speed + acceleration * std::min(age, 1.0F / group.damping) + group.carried) * group.gain;
    }

    return (group.birth.speed + group.carried + acceleration * age) * std::exp(-group.damping * age) * group.gain;
}

math::Box3D BirthLog3D::getPlaces(const Group& group) const noexcept {
    const float age = getAge(group);
    const bool damped = group.damping > 0.0F;
    const float growth = damped ? group.gain : std::exp(-group.damping * age) * group.gain;

    // The meters for each meter per second at the birth and for each meter per second squared since, over steps that move by the speed at their end.
    const float coasting = (damped ? std::min(age, 1.0F / group.damping) : age) * growth;
    const float falling = (damped ? std::min(0.5F * age * (age + longestStep), age / group.damping) : 0.5F * age * (age + longestStep)) * growth;
    const math::Box3D around = group.birth.box.expanded(group.birth.speed * coasting + group.carried * age * growth + group.acceleration * falling);
    return {around.min + math::Vec3::min(group.lowestGravity, {}) * falling, around.max + math::Vec3::max(group.highestGravity, {}) * falling};
}

math::Box3D BirthLog3D::getPlaces() const noexcept {
    if (groups.empty()) {
        return {};
    }

    math::Box3D box = getPlaces(groups.front());
    for (const Group& group : groups) {
        box = box.merged(getPlaces(group));
    }

    return box;
}

math::Box3D BirthLog3D::getBounds() const noexcept {
    if (groups.empty()) {
        return {};
    }

    math::Box3D box = getPlaces(groups.front());
    for (const Group& group : groups) {
        box = box.merged(getPlaces(group).expanded(group.birth.extent + group.birth.stretch * getSpeed(group) * 0.5F));
    }

    return box;
}

float BirthLog3D::getSpeed() const noexcept {
    float speed = 0.0F;
    for (const Group& group : groups) {
        speed = std::max(speed, getSpeed(group));
    }

    return speed;
}

} // namespace haylen::particles3d
