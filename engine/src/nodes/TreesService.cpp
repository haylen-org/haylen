#include "nodes/TreesService.hpp"

#include <format>
#include <string>
#include <utility>
#include <vector>

#include "core/ContractEnums.hpp"
#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/NodeKeys.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::nodes {

std::uint64_t TreesService::add(std::uint64_t tree, std::uint64_t parent, std::string_view name) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    return objectsOf(*found).add(*found, NodeKeys::requireOrRoot(*found, parent), name).getKey();
}

std::uint64_t TreesService::load(std::uint64_t tree, std::uint64_t parent, const core::Variant& description) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node under = NodeKeys::requireOrRoot(*found, parent);
    // clang-format off
    return core::ContractError::asInvalidResult([&] {
        return NodeSerializer::load(*found, under, core::VariantJson::toJson(description), plugin.getComponentTypes(), plugin.getPrefabKinds()).getKey();
    });
    // clang-format on
}

const core::Variant& TreesService::save(std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node saved = NodeKeys::require(*found, node);
    answer = core::ContractError::asInvalidResult([&] { return core::VariantJson::fromJson(NodeSerializer::save(saved)); });
    return answer;
}

std::uint64_t TreesService::clone(std::uint64_t tree, std::uint64_t node, std::uint64_t parent) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node source = NodeKeys::require(*found, node);
    return found->clone(source, NodeKeys::requireOrRoot(*found, parent)).getKey();
}

void TreesService::setParent(std::uint64_t tree, std::uint64_t node, const TreesClient::ParentOptions& options) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    Node moved = NodeKeys::require(*found, node);
    const Node parent = NodeKeys::requireOrRoot(*found, options.parent);
    core::ContractError::asInvalidResult([&] { moved.setParent(parent, options.keepWorld); });
}

void TreesService::destroy(std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    NodeKeys::require(*found, node).destroy();
}

void TreesService::clear(std::uint64_t tree) {
    NodeKeys::requireTree(plugin, tree)->clear();
}

std::uint64_t TreesService::find(std::uint64_t tree, std::uint64_t from, std::string_view path) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node start = NodeKeys::requireOrRoot(*found, from);
    const Node node = start.isValid() ? start.find(path) : found->find(path);
    return node.isValid() ? node.getKey() : 0;
}

std::uint64_t TreesService::getParent(std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node parent = NodeKeys::require(*found, node).getParent();
    return parent.isValid() ? parent.getKey() : 0;
}

void TreesService::getChildren(std::uint64_t tree, std::uint64_t node, HaylenSink children) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node parent = NodeKeys::requireOrRoot(*found, node);
    write(parent.isValid() ? parent.getChildren() : found->getRoots(), children);
}

std::uint64_t TreesService::getSize(std::uint64_t tree) {
    return NodeKeys::requireTree(plugin, tree)->size();
}

void TreesService::addTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    NodeKeys::require(*found, node).addTag(tag);
}

void TreesService::removeTag(std::uint64_t tree, std::uint64_t node, std::string_view tag) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    NodeKeys::require(*found, node).removeTag(tag);
}

void TreesService::getTags(std::uint64_t tree, std::uint64_t node, HaylenSink tags) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    for (const std::string& tag : NodeKeys::require(*found, node).getTags()) {
        const HaylenNodesTreesTag written = TreesClient::Tag::toC({.name = tag, .next = nullptr});
        tags.write(tags.user, &written);
    }
}

void TreesService::findTagged(std::uint64_t tree, std::string_view tag, HaylenSink nodes) {
    write(NodeKeys::requireTree(plugin, tree)->findTagged(tag), nodes);
}

HaylenInstance TreesService::getNode(std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    return objectsOf(*found).show(NodeKeys::require(*found, node));
}

void TreesService::writeTransforms(std::uint64_t tree, std::span<const std::uint64_t> nodes, varn_dataview* values) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        const core::FloatBuffer floats(varn::dataview::DataView::share(values));
        objectsOf(*found).writeTransforms(*found, nodes, floats.getValues());
    });
    // clang-format on
}

void TreesService::readTransforms(std::uint64_t tree, std::span<const std::uint64_t> nodes, varn_dataview* values) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        core::FloatBuffer floats(varn::dataview::DataView::share(values));
        objectsOf(*found).readTransforms(*found, nodes, floats.getValues());
    });
    // clang-format on
}

void TreesService::update(std::uint64_t tree) {
    NodeKeys::requireTree(plugin, tree)->update(&engine->getJobs());
}

void TreesService::resetInterpolation(std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    objectsOf(*found).resetInterpolation(NodeKeys::require(*found, node));
}

void TreesService::addComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, const core::Variant& options) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node holder = NodeKeys::require(*found, node);
    const std::shared_ptr<const ComponentType> added = NodeKeys::requireType(plugin, type);
    core::ContractError::asInvalidResult([&] { static_cast<void>(holder.addComponent(added, options.isNil() ? core::Json::object() : core::VariantJson::toJson(options))); });
}

void TreesService::removeComponent(std::uint64_t tree, std::uint64_t node, std::string_view type) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    Component component = NodeKeys::require(*found, node).findComponent(NodeKeys::requireType(plugin, type));
    if (component.isValid()) {
        component.remove();
    }
}

void TreesService::getComponents(std::uint64_t tree, std::uint64_t node, HaylenSink components) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    for (const Component& component : NodeKeys::require(*found, node).getComponents()) {
        const HaylenNodesTreesComponent written = TreesClient::Component::toC({.type = component.getType()->getName(), .next = nullptr});
        components.write(components.user, &written);
    }
}

const core::Variant& TreesService::getComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Component component(NodeKeys::require(*found, node), NodeKeys::requireType(plugin, type));
    answer = core::ContractError::asInvalidResult([&] { return component.get(property); });
    return answer;
}

void TreesService::setComponentProperty(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view property, const core::Variant& value) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    Component component(NodeKeys::require(*found, node), NodeKeys::requireType(plugin, type));
    core::ContractError::asInvalidResult([&] { component.set(property, value); });
}

void TreesService::setProcessMode(std::uint64_t tree, core::ProcessMode mode) {
    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    found->setProcessMode(core::ContractEnums::convert<core::ProcessMode>(mode, "process mode"));
}

core::ProcessMode TreesService::getProcessMode(std::uint64_t tree) {
    return NodeKeys::requireTree(plugin, tree)->getProcessMode();
}

// The service holds the callback before anything can fail, so a refused listener is released too, and a node that goes releases the listeners that it had.
void TreesService::listen(std::uint64_t tree, std::uint64_t node, NodeEvent event, HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of a node needs a callback.");
    }

    const std::shared_ptr<NodeTree> found = NodeKeys::requireTree(plugin, tree);
    const Node target = NodeKeys::require(*found, node);
    const auto kind = core::ContractEnums::convert<NodeEvent>(event, "event of a node");
    core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));
    // clang-format off
    target.on(kind, [held, tree, node, kind](const Node& subject) {
        const HaylenNodesTreesHeard arguments = TreesClient::Heard::toC({.tree = tree, .node = node, .event = kind, .subject = subject.getKey(), .next = nullptr});
        held->invoke(arguments.header);
    }, {.priority = 0, .once = false, .owner = lifetime});
    // clang-format on
}

void TreesService::listenComponent(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of a component needs a callback.");
    }

    const Component component = NodeKeys::requireComponent(*engine, tree, node, NodeKeys::requireType(plugin, type));
    core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));
    // clang-format off
    core::ContractError::asInvalidResult([&] {
        component.on(event, [held, tree, node, typeName = std::string(type), eventName = std::string(event)](const core::Variant& value) {
            const HaylenNodesTreesTold arguments = TreesClient::Told::toC({.tree = tree, .node = node, .type = typeName, .event = eventName, .value = value, .next = nullptr});
            held->invoke(arguments.header);
        }, {.owner = lifetime});
    });
    // clang-format on
}

core::SnapshotPartClient TreesService::makeSnapshotPart(std::uint64_t tree, HaylenOwner owner) {
    return parts.watch(NodeKeys::requireTree(plugin, tree), engine->getKernel().getLifetimes().toLifetime(owner));
}

void TreesService::write(const std::vector<Node>& nodes, HaylenSink sink) {
    for (const Node& node : nodes) {
        const HaylenNodesTreesEntry written = TreesClient::Entry::toC({.node = node.getKey(), .next = nullptr});
        sink.write(sink.user, &written);
    }
}

} // namespace haylen::nodes
