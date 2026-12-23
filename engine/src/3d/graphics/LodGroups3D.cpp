#include "haylen/3d/graphics/LodGroups3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

LodGroup3D LodGroups3D::add(const Options& options) {
    checkOptions(options);
    checkParent(options, kNone);
    std::uint32_t slot = 0;
    if (freeSlots.empty()) {
        slot = static_cast<std::uint32_t>(groups.size());
        groups.emplace_back();
    } else {
        slot = freeSlots.back();
        freeSlots.pop_back();
    }

    Group& group = groups[slot];
    group.options = options;
    group.bounds = options.bounds.value_or(math::Sphere3D{});
    group.level = options.minLodLevel;
    group.used = true;
    ++count;
    joinParent(slot);
    return {.slot = slot, .generation = group.generation};
}

void LodGroups3D::remove(LodGroup3D group) {
    if (!contains(group)) {
        return;
    }

    Group& entry = groups[group.slot];
    while (!entry.instances.empty()) {
        leave(entry.instances.back());
    }

    while (!entry.groups.empty()) {
        const std::uint32_t child = entry.groups.back();
        leaveParent(child);
        groups[child].options.lodGroup = {};
        groups[child].options.lodGroupLevel = 0;
        spread(child, false);
    }

    // A new generation keeps the old handle from naming the group that takes the slot later, and 0 stays the generation of no group.
    leaveParent(group.slot);
    entry.used = false;
    entry.generation = entry.generation == 0xFFFFFFFFU ? 1 : entry.generation + 1;
    freeSlots.push_back(group.slot);
    ordered = false;
    --count;
}

bool LodGroups3D::contains(LodGroup3D group) const noexcept {
    return group.isValid() && group.slot < groups.size() && groups[group.slot].used && groups[group.slot].generation == group.generation;
}

void LodGroups3D::set(LodGroup3D group, const Options& value) {
    const std::uint32_t slot = slotOf(group);
    checkOptions(value);
    checkParent(value, slot);
    Group& entry = groups[slot];
    const std::size_t levels = value.screenSizes.size();
    const bool holdsInstances = std::ranges::any_of(entry.instances, [this, levels](std::uint32_t instance) { return members[instance].level > levels; });
    if (holdsInstances || std::ranges::any_of(entry.groups, [this, levels](std::uint32_t child) { return groups[child].options.lodGroupLevel > levels; })) {
        throw std::invalid_argument(std::format("A group of levels of detail keeps a screen size for each level that has members, but {} were given. Move the members of the later levels first.", levels));
    }

    leaveParent(slot);
    entry.options = value;
    entry.level = std::clamp(entry.level, value.minLodLevel, static_cast<std::uint32_t>(levels));
    if (value.bounds) {
        entry.bounds = *value.bounds;
    }

    joinParent(slot);
}

const LodGroups3D::Group& LodGroups3D::get(LodGroup3D group) const {
    return groups[slotOf(group)];
}

void LodGroups3D::join(std::uint32_t instance, const Membership& value) {
    checkMembership(value);
    leave(instance);
    if (!value.group.isValid()) {
        return;
    }

    if (instance >= members.size()) {
        members.resize(static_cast<std::size_t>(instance) + 1);
    }

    const std::uint32_t slot = value.group.slot;
    Group& group = groups[slot];
    members[instance] = {.group = slot, .level = value.level, .entry = static_cast<std::uint32_t>(group.instances.size()), .leftOut = isLeftOut(slot) || value.level != group.level};
    group.instances.push_back(instance);
    markMoved(slot);
}

// The last instance of the group takes the entry of the one that leaves.
void LodGroups3D::leave(std::uint32_t instance) noexcept {
    if (instance >= members.size() || members[instance].group == kNone) {
        return;
    }

    const Member left = members[instance];
    std::vector<std::uint32_t>& instances = groups[left.group].instances;
    instances[left.entry] = instances.back();
    members[instances[left.entry]].entry = left.entry;
    instances.pop_back();
    members[instance] = {};
    markMoved(left.group);
}

void LodGroups3D::checkMembership(const Membership& value) const {
    if (!value.group.isValid()) {
        if (value.level != 0) {
            throw std::invalid_argument("A level in a group of levels of detail needs the group that holds it.");
        }

        return;
    }

    const std::size_t levels = groups[slotOf(value.group)].options.screenSizes.size();
    if (value.level > levels) {
        throw std::invalid_argument(std::format("The group of levels of detail has the levels 0 to {}, one after the first for each of its screen sizes, but the level {} was asked for.", levels, value.level));
    }
}

LodGroups3D::Membership LodGroups3D::getMembership(std::uint32_t instance) const noexcept {
    if (instance >= members.size() || members[instance].group == kNone) {
        return {};
    }

    const Member& member = members[instance];
    return {.group = {.slot = member.group, .generation = groups[member.group].generation}, .level = member.level};
}

bool LodGroups3D::isDetailed(std::uint32_t instance) const noexcept {
    if (instance >= members.size()) {
        return true;
    }

    std::uint32_t level = members[instance].level;
    std::uint32_t slot = members[instance].group;
    while (slot != kNone) {
        if (level != groups[slot].options.minLodLevel) {
            return false;
        }

        level = groups[slot].options.lodGroupLevel;
        slot = groups[slot].parent;
    }

    return true;
}

void LodGroups3D::move(std::uint32_t instance) noexcept {
    if (instance < members.size() && members[instance].group != kNone) {
        markMoved(members[instance].group);
    }
}

void LodGroups3D::shiftOrigin(const math::DVec3& offset) noexcept {
    for (Group& group : groups) {
        group.bounds.center = offset.rebase(group.bounds.center);
        if (group.options.bounds) {
            group.options.bounds->center = offset.rebase(group.options.bounds->center);
        }
    }
}

void LodGroups3D::markMoved(std::uint32_t slot) noexcept {
    groups[slot].moved = true;
    moved = true;
}

// A group measures its members before the group around it measures it.
void LodGroups3D::update(core::FunctionRef<const math::Sphere3D&(std::uint32_t)> getBounds) {
    if (!ordered) {
        sort();
    }

    if (!moved) {
        return;
    }

    moved = false;
    for (std::size_t index = order.size(); index > 0; --index) {
        Group& group = groups[order[index - 1]];
        if (!group.moved) {
            continue;
        }

        group.moved = false;
        if (!group.options.bounds) {
            group.bounds = measure(group, getBounds);
        }

        if (group.parent != kNone) {
            groups[group.parent].moved = true;
        }
    }
}

// A group whose shown levels have no members yet measures its first level that has any. The sphere shares the middle of the box around the spheres of the members, and reaches the farthest one.
math::Sphere3D LodGroups3D::measure(const Group& group, core::FunctionRef<const math::Sphere3D&(std::uint32_t)> getBounds) const {
    std::uint32_t first = kNone;
    std::uint32_t shown = kNone;
    // clang-format off
    const auto find = [&](std::uint32_t level) {
        first = std::min(first, level);
        shown = level >= group.options.minLodLevel ? std::min(shown, level) : shown;
    };
    // clang-format on

    for (const std::uint32_t instance : group.instances) {
        find(members[instance].level);
    }

    for (const std::uint32_t child : group.groups) {
        find(groups[child].options.lodGroupLevel);
    }

    first = shown != kNone ? shown : first;

    // clang-format off
    const auto visit = [&](auto&& take) {
        for (const std::uint32_t instance : group.instances) {
            if (members[instance].level == first) {
                take(getBounds(instance));
            }
        }

        for (const std::uint32_t child : group.groups) {
            if (groups[child].options.lodGroupLevel == first) {
                take(groups[child].bounds);
            }
        }
    };
    // clang-format on

    std::optional<math::Box3D> box;
    visit([&box](const math::Sphere3D& bounds) { box = box ? box->merged(bounds.getBounds()) : bounds.getBounds(); });
    if (!box) {
        return {};
    }

    math::Sphere3D sphere{.center = (box->min + box->max) * 0.5F};
    visit([&sphere](const math::Sphere3D& bounds) { sphere.radius = std::max(sphere.radius, math::Vec3::distance(sphere.center, bounds.center) + bounds.radius); });
    return sphere;
}

void LodGroups3D::keepLevel(std::uint32_t group, std::uint32_t level) {
    if (groups[group].level != level) {
        groups[group].level = level;
        spread(group, isLeftOut(group));
    }
}

std::uint32_t LodGroups3D::slotOf(LodGroup3D group) const {
    if (!contains(group)) {
        throw std::invalid_argument("The group of levels of detail is not in this render world, since it was removed or belongs to another world.");
    }

    return group.slot;
}

void LodGroups3D::checkOptions(const Options& value) {
    float above = 1.0F;
    for (const float size : value.screenSizes) {
        if (!(size > 0.0F && size < above)) {
            throw std::invalid_argument("The screen sizes of a group of levels of detail must run from below 1 to above 0, each below the one before it.");
        }

        above = size;
    }

    if (!(std::isfinite(value.lodBias) && value.lodBias > 0.0F)) {
        throw std::invalid_argument("The bias of a group of levels of detail must be a finite number above 0.");
    }

    if (value.minLodLevel > value.screenSizes.size()) {
        throw std::invalid_argument(std::format("The finest level of a group of levels of detail runs from 0 to {}, one after the first for each of its screen sizes, but {} was given.", value.screenSizes.size(), value.minLodLevel));
    }

    if (value.bounds && !(value.bounds->center.isFinite() && std::isfinite(value.bounds->radius) && value.bounds->radius > 0.0F)) {
        throw std::invalid_argument("The bounds of a group of levels of detail must be a sphere with a finite center and a radius above 0.");
    }
}

// The groups above the group are walked once, so the depth that they reach with the groups below it is known before anything changes.
void LodGroups3D::checkParent(const Options& value, std::uint32_t slot) const {
    checkMembership({.group = value.lodGroup, .level = value.lodGroupLevel});
    if (!value.lodGroup.isValid()) {
        return;
    }

    std::uint32_t depth = slot == kNone ? 1 : getHeight(slot);
    for (std::uint32_t above = value.lodGroup.slot; above != kNone; above = groups[above].parent) {
        if (above == slot) {
            throw std::invalid_argument("A group of levels of detail cannot be a member of itself or of a group inside it.");
        }

        ++depth;
    }

    if (depth > kMaxDepth) {
        throw std::invalid_argument(std::format("At most {} groups of levels of detail lie one inside another.", kMaxDepth));
    }
}

std::uint32_t LodGroups3D::getHeight(std::uint32_t slot) const noexcept {
    std::uint32_t height = 0;
    for (const std::uint32_t child : groups[slot].groups) {
        height = std::max(height, getHeight(child));
    }

    return height + 1;
}

bool LodGroups3D::isLeftOut(std::uint32_t slot) const noexcept {
    while (groups[slot].parent != kNone) {
        const Group& parent = groups[groups[slot].parent];
        if (parent.level != groups[slot].options.lodGroupLevel) {
            return true;
        }

        slot = groups[slot].parent;
    }

    return false;
}

void LodGroups3D::joinParent(std::uint32_t slot) {
    Group& group = groups[slot];
    if (group.options.lodGroup.isValid()) {
        group.parent = group.options.lodGroup.slot;
        groups[group.parent].groups.push_back(slot);
    }

    ordered = false;
    markMoved(slot);
    spread(slot, isLeftOut(slot));
}

void LodGroups3D::leaveParent(std::uint32_t slot) noexcept {
    const std::uint32_t parent = groups[slot].parent;
    if (parent == kNone) {
        return;
    }

    std::erase(groups[parent].groups, slot);
    groups[slot].parent = kNone;
    markMoved(parent);
}

void LodGroups3D::sort() {
    ordered = true;
    order.clear();
    for (std::uint32_t slot = 0; slot < groups.size(); ++slot) {
        if (groups[slot].used && groups[slot].parent == kNone) {
            order.push_back(slot);
        }
    }

    for (std::size_t index = 0; index < order.size(); ++index) {
        const std::vector<std::uint32_t>& children = groups[order[index]].groups;
        order.insert(order.end(), children.begin(), children.end());
    }
}

void LodGroups3D::spread(std::uint32_t slot, bool leftOut) noexcept {
    const Group& group = groups[slot];
    for (const std::uint32_t instance : group.instances) {
        members[instance].leftOut = leftOut || members[instance].level != group.level;
    }

    for (const std::uint32_t child : group.groups) {
        spread(child, leftOut || groups[child].options.lodGroupLevel != group.level);
    }
}

} // namespace haylen::graphics3d
