#include "3d/graphics/LodGroupComponent3D.hpp"

#include <algorithm>
#include <utility>

namespace haylen::graphics3d {

LodGroupComponent3D::LodGroupComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Entry>()), pools(std::make_shared<Pools>()) {}

std::uint32_t LodGroupComponent3D::Entry::getLodLevel() const {
    return world != nullptr && world->containsLodGroup(group) ? world->getLodGroupLevel(group) : options.minLodLevel;
}

void LodGroupComponent3D::Entry::describe(core::TypeBuilder<Entry>& type) {
    using Group = LodGroups3D::Options;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("LodGroupComponent3D");
    type.defaults();
    type.nested<&Entry::options, &Group::screenSizes>("screenSizes", {.flags = saved});
    type.nested<&Entry::options, &Group::lodBias>("lodBias", {.flags = saved});
    type.nested<&Entry::options, &Group::minLodLevel>("minLodLevel", {.flags = saved});
    type.nested<&Entry::options, &Group::lodGroupLevel>("lodGroupLevel", {.flags = saved});
    type.property<&Entry::getLodLevel>("lodLevel", {.flags = {.inspect = true}});
}

LodGroupComponent3D::Pool* LodGroupComponent3D::find(const nodes3d::NodeTree3D& tree) const noexcept {
    const auto found = std::ranges::find_if(pools->list, [&tree](const Pool* pool) { return &pool->getTree() == &tree; });
    return found != pools->list.end() ? *found : nullptr;
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> LodGroupComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

LodGroupComponent3D::Pool::Pool(const LodGroupComponent3D& groupType, nodes3d::NodeTree3D& owner) : ComponentPool(groupType), pools(groupType.pools), tree(owner) {
    pools->list.push_back(this);
}

LodGroupComponent3D::Pool::~Pool() {
    std::erase(pools->list, this);
    releaseAll();
}

void LodGroupComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
    bySlot[node.getIndex()] = entries.size() - 1;
    stale = true;
}

// The members of a group that leaves join the group around it, if any, in the next `sync`.
void LodGroupComponent3D::Pool::remove(std::size_t index) {
    if (attached) {
        attached->removeLodGroup(entries[index].group);
    }

    bySlot.erase(entries[index].node.getIndex());
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
        bySlot[entries[index].node.getIndex()] = index;
    }

    entries.pop_back();
    stale = true;
}

// A component whose tree has a group around it keeps that group. The level of a component without one means nothing until its node moves below a group.
void LodGroupComponent3D::Pool::apply(std::size_t index) {
    const Entry& entry = entries[index];
    if (!attached || !attached->containsLodGroup(entry.group)) {
        LodGroups3D::checkOptions(entry.options);
        return;
    }

    LodGroups3D::Options options = entry.options;
    options.lodGroup = attached->getLodGroup(entry.group).lodGroup;
    options.lodGroupLevel = options.lodGroup.isValid() ? options.lodGroupLevel : 0;
    attached->setLodGroup(entry.group, options);
}

void LodGroupComponent3D::Pool::run(nodes::Phase, const Batch&) {}

bool LodGroupComponent3D::Pool::sync(const std::shared_ptr<RenderWorld3D>& world, std::span<const std::uint32_t> moved) {
    if (world != attached) {
        releaseAll();
        attached = world;
        stale = true;
    }

    if (!attached) {
        return false;
    }

    // A node that moved keeps its group unless it moved below another one.
    for (const std::uint32_t slot : moved) {
        const auto found = bySlot.find(slot);
        if (stale || found == bySlot.end()) {
            continue;
        }

        const Entry& entry = entries[found->second];
        stale = entry.node.isValid() && find(entry.node.getParent()) != attached->getLodGroup(entry.group).lodGroup;
    }

    if (!stale) {
        return false;
    }

    build();
    stale = false;
    return true;
}

// Every group leaves the one around it first, so groups that trade places never lie inside each other on the way.
void LodGroupComponent3D::Pool::build() {
    for (Entry& entry : entries) {
        LodGroups3D::Options alone = entry.options;
        alone.lodGroupLevel = 0;
        if (entry.group.isValid()) {
            attached->setLodGroup(entry.group, alone);
        } else {
            entry.group = attached->addLodGroup(alone);
            entry.world = attached.get();
        }
    }

    for (const Entry& entry : entries) {
        LodGroups3D::Options options = entry.options;
        options.lodGroup = find(entry.node.getParent());
        if (options.lodGroup.isValid()) {
            attached->setLodGroup(entry.group, options);
        }
    }
}

LodGroup3D LodGroupComponent3D::Pool::find(const nodes3d::Node3D& node) const {
    for (nodes3d::Node3D holder = node; holder.isValid(); holder = holder.getParent()) {
        const auto found = bySlot.find(holder.getIndex());
        if (found != bySlot.end()) {
            return entries[found->second].group;
        }
    }

    return {};
}

void LodGroupComponent3D::Pool::releaseAll() {
    for (Entry& entry : entries) {
        if (attached) {
            attached->removeLodGroup(entry.group);
        }

        entry.group = {};
        entry.world = nullptr;
    }
}

} // namespace haylen::graphics3d
