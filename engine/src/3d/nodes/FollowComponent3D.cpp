#include "3d/nodes/FollowComponent3D.hpp"

#include <utility>

#include "3d/nodes/NodePlacer3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::nodes3d {

FollowComponent3D::FollowComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Settings>()) {}

void FollowComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("FollowComponent3D");
    type.defaults();
    type.field<&Settings::target>("target", {.flags = saved});
    type.nested<&Settings::parts, &Inheritance3D::position>("followPosition", {.flags = saved});
    type.nested<&Settings::parts, &Inheritance3D::rotation>("followRotation", {.flags = saved});
    type.nested<&Settings::parts, &Inheritance3D::scale>("followScale", {.flags = saved});
    type.field<&Settings::offsetPosition>("offsetPosition", {.flags = animated, .unit = "meters"});
    type.field<&Settings::offsetRotation>("offsetRotation", {.flags = animated});
}

std::unique_ptr<nodes::ComponentPool> FollowComponent3D::createPool(nodes::NodeTree&) const {
    return std::make_unique<Pool>(*this);
}

void FollowComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = Node3D::from(node)});
    bySlot[node.getIndex()] = entries.size() - 1;
}

void FollowComponent3D::Pool::remove(std::size_t index) {
    bySlot.erase(entries[index].node.getIndex());
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
        bySlot[entries[index].node.getIndex()] = index;
    }

    entries.pop_back();
}

void FollowComponent3D::Pool::apply(std::size_t index) {
    Settings& settings = entries[index].settings;
    NodePlacer3D::checkPosition("The follower", settings.offsetPosition);
    settings.offsetRotation = NodePlacer3D::checkRotation("The follower", settings.offsetRotation);
}

void FollowComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    ++runs;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        place(index, batch.active);
    }
}

const Node3D& FollowComponent3D::Pool::findTarget(Entry& entry) const {
    if (!entry.target.isValid() || entry.found != entry.settings.target) {
        entry.target = NodePlacer3D::findNode(entry.node, entry.settings.target);
        entry.found = entry.settings.target;
    }

    return entry.target;
}

void FollowComponent3D::Pool::placeChain(const Node3D& node, std::span<const std::uint8_t> active) {
    for (Node3D above = node; above.isValid(); above = above.getParent()) {
        if (const auto found = bySlot.find(above.getIndex()); found != bySlot.end()) {
            place(found->second, active);
        }
    }
}

void FollowComponent3D::Pool::place(std::size_t index, std::span<const std::uint8_t> active) {
    Entry& entry = entries[index];
    if (entry.placed == runs) {
        return;
    }

    entry.placed = runs;
    if (active[index] == 0 || entry.settings.target.empty()) {
        return;
    }

    const Node3D target = findTarget(entry);
    if (!target.isValid()) {
        if (!entry.warned) {
            core::Log::warning("The \"follow3d\" of \"{}\" finds no node at \"{}\", so it stays where it is.", entry.node.getPath(), entry.settings.target);
            entry.warned = true;
        }

        return;
    }

    entry.warned = false;
    placeChain(target, active);
    placeChain(entry.node.getParent(), active);
    const Settings& settings = entry.settings;
    NodePlacer3D::place(entry.node, target, math::Mat4::compose(settings.offsetPosition, settings.offsetRotation, {1.0F, 1.0F, 1.0F}), settings.parts);
}

} // namespace haylen::nodes3d
