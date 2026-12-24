#include "haylen/3d/graphics/ClipGroups3D.hpp"

#include <algorithm>
#include <atomic>
#include <stdexcept>
#include <utility>

namespace haylen::graphics3d {

ClipGroups3D::ClipGroups3D() {
    static std::atomic<std::uint32_t> lastWorld;
    world = ++lastWorld;
}

// The options come as a copy, since they may be those of another group, which moves as the groups grow.
ClipGroup3D ClipGroups3D::add(Options options) {
    check(options);
    checkMember(options.parent);
    if (freeSlots.empty()) {
        freeSlots.push_back(static_cast<std::uint32_t>(groups.size()));
        groups.emplace_back();
    }

    const std::uint32_t slot = freeSlots.back();
    Group& group = groups[slot];
    group.options = std::move(options);
    group.frame.now = place(group.options.frame);
    group.frame.before = group.frame.now;
    group.version = ++lastVersion;
    group.used = true;
    freeSlots.pop_back();
    return {.slot = slot, .generation = group.generation, .world = world};
}

// The groups inside the removed one take a new version, since fewer planes cut them now.
void ClipGroups3D::remove(ClipGroup3D group) {
    if (!contains(group)) {
        return;
    }

    for (Group& inner : groups) {
        if (inner.used && inner.options.parent == group) {
            inner.options.parent = {};
            inner.version = ++lastVersion;
        }
    }

    Group& removed = groups[group.slot];
    removed.options = {};
    removed.used = false;
    ++removed.generation;
    ++lastVersion;
    freeSlots.push_back(group.slot);
}

bool ClipGroups3D::contains(ClipGroup3D group) const noexcept {
    return find(group) != nullptr;
}

void ClipGroups3D::set(ClipGroup3D group, const Options& value) {
    Group& changed = getGroup(group);
    if (changed.options == value) {
        return;
    }

    check(value);
    checkMember(value.parent);
    for (const Group* outer = find(value.parent); outer != nullptr; outer = find(outer->options.parent)) {
        if (outer == &changed) {
            throw std::invalid_argument("A clip group cannot lie inside itself.");
        }
    }

    if (changed.options.frame != value.frame) {
        changed.frame.now = place(value.frame);
    }

    changed.options = value;
    changed.version = ++lastVersion;
}

const ClipGroups3D::Options& ClipGroups3D::get(ClipGroup3D group) const {
    const Group* found = find(group);
    if (found == nullptr) {
        throw std::invalid_argument("The render world holds no such clip group.");
    }

    return found->options;
}

void ClipGroups3D::checkMember(ClipGroup3D group) const {
    if (group.isValid() && !contains(group)) {
        throw std::invalid_argument("The render world holds no such clip group.");
    }
}

std::size_t ClipGroups3D::countPlanes(ClipGroup3D group, bool forShadow) const noexcept {
    std::size_t count = 0;
    for (const Group* outer = find(group); outer != nullptr; outer = find(outer->options.parent)) {
        count += !forShadow || outer->options.shadows ? outer->options.planes.size() : 0;
    }

    return count;
}

void ClipGroups3D::gather(ClipGroup3D group, bool forShadow, ClipPlanes3D& planes) const {
    for (const Group* outer = find(group); outer != nullptr; outer = find(outer->options.parent)) {
        if (!forShadow || outer->options.shadows) {
            planes.add(outer->options.planes, outer->options.mode);
        }
    }
}

std::optional<ClipGroups3D::Frame> ClipGroups3D::findFrame(ClipGroup3D group, bool forShadow, std::size_t plane) const noexcept {
    std::size_t end = 0;
    for (const Group* outer = find(group); outer != nullptr; outer = find(outer->options.parent)) {
        end += !forShadow || outer->options.shadows ? outer->options.planes.size() : 0;
        if (plane < end) {
            return outer->frame;
        }
    }

    return std::nullopt;
}

void ClipGroups3D::keepFrames() noexcept {
    for (Group& group : groups) {
        group.frame.before = group.frame.now;
    }
}

const Material3D* ClipGroups3D::findCap(ClipGroup3D group) const noexcept {
    for (const Group* outer = find(group); outer != nullptr; outer = find(outer->options.parent)) {
        if (outer->options.cap) {
            return &*outer->options.cap;
        }
    }

    return nullptr;
}

// Every change takes a number above all before it, so the largest of the group and the groups around it tells of each one.
std::uint64_t ClipGroups3D::getVersion(ClipGroup3D group) const noexcept {
    std::uint64_t version = 0;
    for (const Group* outer = find(group); outer != nullptr; outer = find(outer->options.parent)) {
        version = std::max(version, outer->version);
    }

    return version;
}

void ClipGroups3D::shiftOrigin(const math::DVec3& offset) noexcept {
    for (Group& group : groups) {
        if (!group.used) {
            continue;
        }

        group.options.frame = offset.rebase(group.options.frame);
        group.frame.now.position -= offset;
        group.frame.before.position -= offset;
        for (math::Plane3D& plane : group.options.planes) {
            plane = offset.rebase(plane);
        }

        group.version = ++lastVersion;
    }
}

void ClipGroups3D::check(const Options& options) {
    ClipPlanes3D::check(options.planes);
    if (options.cap) {
        Material3D::checkClipCap(options.cap->getOptions());
    }

    if (!options.frame.isAffine() || !options.frame.isInvertible() || !options.frame.getTranslation().isFinite()) {
        throw std::invalid_argument("The frame of a clip group is a placement in the world, such as the transform of an instance, so it needs an affine matrix of finite numbers that scales no axis to zero.");
    }
}

ClipGroups3D::Placement ClipGroups3D::place(const math::Mat4& frame) {
    const math::Mat4::Decomposition parts = frame.decompose();
    return {.position = math::DVec3::fromVec3(parts.translation), .rotation = parts.rotation.getNormalized()};
}

const ClipGroups3D::Group* ClipGroups3D::find(ClipGroup3D group) const noexcept {
    const bool held = group.world == world && group.slot < groups.size() && groups[group.slot].used && groups[group.slot].generation == group.generation;
    return held ? &groups[group.slot] : nullptr;
}

ClipGroups3D::Group& ClipGroups3D::getGroup(ClipGroup3D group) {
    static_cast<void>(get(group));
    return groups[group.slot];
}

} // namespace haylen::graphics3d
