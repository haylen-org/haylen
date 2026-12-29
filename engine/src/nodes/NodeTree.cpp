#include "haylen/nodes/NodeTree.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <format>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::nodes {

std::uint32_t NodeTree::insert(std::int32_t parent, const CommonProperties& properties) {
    checkThread();
    if (count >= kMaxNodes) {
        throw std::length_error("A node tree holds at most 16777216 nodes.");
    }

    const std::int32_t index = allocate();
    const auto slot = static_cast<std::uint32_t>(index);
    enabled[slot] = properties.enabled ? 1 : 0;
    Detail& detail = details[slot];
    detail.name = properties.name;
    detail.data = properties.data;
    detail.origin = properties.origin;
    link(index, parent);
    links[slot].joined = ++joinedCount;
    ++count;
    orderChanged = true;

    for (const std::string& tag : properties.tags) {
        addTag(slot, tag);
    }

    return slot;
}

// The copy reads the whole subtree before it adds a node, so a parent inside the subtree never takes part of its own copy, and no listener runs until the copy is complete.
Node NodeTree::clone(const Node& source, const Node& parent) {
    checkThread();
    const std::uint32_t root = check(source);
    const std::int32_t target = parent == Node{} ? kNone : static_cast<std::int32_t>(check(parent));

    std::vector<Copy> copies;
    std::vector<std::pair<std::uint32_t, std::int32_t>> stack{{root, kNone}};
    while (!stack.empty()) {
        const auto [index, copiedParent] = stack.back();
        stack.pop_back();

        const auto position = static_cast<std::int32_t>(copies.size());
        copies.push_back({.source = index, .parent = copiedParent});
        for (std::int32_t child = links[index].lastChild; child != kNone; child = links[static_cast<std::size_t>(child)].previous) {
            stack.emplace_back(static_cast<std::uint32_t>(child), position);
        }
    }

    std::vector<std::pair<Node, Node>> made;
    made.reserve(copies.size());
    for (const Copy& copy : copies) {
        const std::int32_t under = copy.parent == kNone ? target : static_cast<std::int32_t>(made[static_cast<std::size_t>(copy.parent)].second.index);
        const Detail& detail = details[copy.source];
        const std::vector<std::string> tags = getTags(copy.source);
        const std::string name = detail.name;
        const core::Json data = detail.data;
        const std::uint32_t index = insert(under, {.name = name, .enabled = enabled[copy.source] != 0, .tags = tags, .data = data, .origin = detail.origin});
        copySlot(copy.source, index);
        markChanged(index);
        made.emplace_back(handle(static_cast<std::int32_t>(copy.source)), handle(static_cast<std::int32_t>(index)));
    }

    for (const auto& [original, copied] : made) {
        components.copyNode(original, copied);
    }

    // What follows the nodes copies its state before the listeners of the parent hear of the copy, since one of them may take it away.
    for (const auto& [original, copied] : made) {
        cloned.emit(original, copied);
    }

    const Node result = made.front().second;
    if (target != kNone) {
        announceChild(parent, result);
    }

    return result;
}

Node NodeTree::find(std::string_view path) const {
    const std::int32_t found = findPath(kNone, path);
    return found == kNone ? Node{} : handle(found);
}

std::vector<Node> NodeTree::getRoots() const {
    std::vector<Node> roots;
    for (std::int32_t index = firstRoot; index != kNone; index = links[static_cast<std::size_t>(index)].next) {
        roots.push_back(handle(index));
    }

    return roots;
}

Node NodeTree::getLastChild(const Node& parent) const {
    const std::int32_t last = parent == Node{} ? lastRoot : links[check(parent)].lastChild;
    return last == kNone ? Node{} : handle(last);
}

std::vector<Node> NodeTree::getChildrenAfter(const Node& parent, const Node& last) const {
    std::vector<Node> children;
    std::int32_t child = parent == Node{} ? lastRoot : links[check(parent)].lastChild;
    while (child != kNone && handle(child) != last) {
        children.push_back(handle(child));
        child = links[static_cast<std::size_t>(child)].previous;
    }

    if (child == kNone && last != Node{}) {
        return {};
    }

    std::ranges::reverse(children);
    return children;
}

std::vector<Node> NodeTree::findTagged(std::string_view tag) const {
    const auto found = tagIds.find(tag);
    if (found == tagIds.end()) {
        return {};
    }

    std::vector<Node> nodes;
    nodes.reserve(tagMembers[found->second].size());
    for (const std::uint32_t index : tagMembers[found->second]) {
        nodes.push_back(handle(static_cast<std::int32_t>(index)));
    }

    return nodes;
}

Node NodeTree::findByKey(std::uint64_t nodeKey) const {
    const auto slot = static_cast<std::uint32_t>(nodeKey & 0xFFFFFFFFU);
    const auto generation = static_cast<std::uint32_t>(nodeKey >> 32U);
    if (slot >= links.size() || !holds(slot, generation)) {
        return {};
    }

    return handle(static_cast<std::int32_t>(slot));
}

// A slot counts its nodes from generation 1, and takes the next generation as its node goes.
bool NodeTree::isGone(std::uint64_t nodeKey) const noexcept {
    const auto slot = static_cast<std::uint32_t>(nodeKey & 0xFFFFFFFFU);
    const auto generation = static_cast<std::uint32_t>(nodeKey >> 32U);
    return slot < links.size() && generation != 0 && generation < links[slot].generation;
}

Node NodeTree::getNodeAt(std::uint32_t index) const {
    if (index >= links.size() || !links[index].alive) {
        return {};
    }

    return handle(static_cast<std::int32_t>(index));
}

void NodeTree::clear() {
    checkThread();
    const std::uint64_t lastJoined = joinedCount;
    while (firstRoot != kNone) {
        release(firstRoot, lastJoined);
    }
}

void NodeTree::clear(core::FailureList& failures) {
    checkThread();
    const std::uint64_t lastJoined = joinedCount;
    while (firstRoot != kNone) {
        release(firstRoot, lastJoined, &failures);
    }
}

void NodeTree::discard(const Node& node) {
    checkThread();
    release(static_cast<std::int32_t>(check(node)), 0);
}

core::Connection NodeTree::on(const Node& node, NodeEvent event, core::Signal<const Node&>::Slot slot, core::Signal<const Node&>::Options options) {
    checkThread();
    static_cast<void>(check(node));
    std::shared_ptr<Watchers>& watcher = watchers[node.getKey()];
    if (!watcher) {
        watcher = std::make_shared<Watchers>();
    }

    return watcher->signals[static_cast<std::size_t>(event)].connect(std::move(slot), std::move(options));
}

void NodeTree::notify(std::uint64_t nodeKey, NodeEvent event, const Node& subject, core::FailureList* failures) {
    const auto found = watchers.find(nodeKey);
    if (found == watchers.end()) {
        return;
    }

    const std::shared_ptr<Watchers> held = found->second;
    tell(held->signals[static_cast<std::size_t>(event)], subject, failures);
}

void NodeTree::tell(core::Signal<const Node&>& signal, const Node& node, core::FailureList* failures) {
    if (failures == nullptr) {
        signal.emit(node);
        return;
    }

    failures->add(signal.emitCollecting(node));
}

void NodeTree::announceChild(const Node& parent, const Node& child) {
    if (heldChildren != nullptr) {
        heldChildren->children.emplace_back(parent, child);
        return;
    }

    notify(parent.getKey(), NodeEvent::ChildAdded, child);
}

void NodeTree::HeldChildren::announce(const Node& later) {
    end();
    for (const auto& [parent, child] : children) {
        if (child != later && child.isValid() && child.getParent() == parent) {
            nodes.announceChild(parent, child);
        }
    }
}

void NodeTree::HeldChildren::complete(const Node& root) {
    try {
        announce();
    } catch (...) {
        if (root.isValid()) {
            core::FailureList later;
            nodes.release(static_cast<std::int32_t>(root.index), nodes.joinedCount, &later);
        }

        throw;
    }
}

void NodeTree::HeldChildren::end() noexcept {
    if (!ended) {
        ended = true;
        nodes.heldChildren = previous;
    }
}

std::uint32_t NodeTree::check(const Node& node) const {
    if (node.tree.lock().get() != this) {
        throw std::logic_error("The node belongs to another tree.");
    }

    checkAlive(node);
    return node.index;
}

void NodeTree::checkAlive(const Node& node) const {
    if (node.index >= links.size() || !holds(node.index, node.generation)) {
        throw std::logic_error("The node was destroyed.");
    }
}

std::string NodeTree::getPath(std::int32_t index) const {
    std::string path = details[static_cast<std::size_t>(index)].name;
    for (std::int32_t parent = parents[static_cast<std::size_t>(index)]; parent != kNone; parent = parents[static_cast<std::size_t>(parent)]) {
        path = details[static_cast<std::size_t>(parent)].name + "/" + path;
    }

    return path;
}

void NodeTree::refuse(const Subject& subject, std::string_view property, std::string_view wanted, std::span<const float> given) const {
    std::string path = subject.node != kNone ? getPath(subject.node) : std::string();
    if (subject.added != nullptr) {
        path += (path.empty() ? "" : "/") + *subject.added;
    }

    std::string text;
    for (const float number : given) {
        text += std::format("{}{}", text.empty() ? "" : ", ", number);
    }

    throw std::invalid_argument(std::format("The property \"{}\" of the node \"{}\" takes {}, while it was given {}.", property, path, wanted, given.size() > 1 ? "(" + text + ")" : text));
}

Node NodeTree::handle(std::int32_t index) const {
    const auto slot = static_cast<std::uint32_t>(index);
    return {std::const_pointer_cast<NodeTree>(shared_from_this()), slot, links[slot].generation};
}

// A node that needs a new slot takes the first slot that the tree never used, which a restore may have left in the arrays.
std::int32_t NodeTree::allocate() {
    std::int32_t index = 0;
    if (!freeSlots.empty()) {
        index = freeSlots.back();
        freeSlots.pop_back();
    } else {
        index = static_cast<std::int32_t>(slotCount);
        ++slotCount;
        if (slotCount > links.size()) {
            links.emplace_back();
            details.emplace_back();
            parents.push_back(kNone);
            enabled.push_back(1);
            changed.push_back(0);
        }
    }

    const auto slot = static_cast<std::uint32_t>(index);
    links[slot].alive = true;
    changed[slot] = 0;
    resetSlot(slot);
    return index;
}

void NodeTree::link(std::int32_t index, std::int32_t parent) {
    Link& entry = links[static_cast<std::size_t>(index)];
    parents[static_cast<std::size_t>(index)] = parent;
    std::int32_t& first = parent == kNone ? firstRoot : links[static_cast<std::size_t>(parent)].firstChild;
    std::int32_t& last = parent == kNone ? lastRoot : links[static_cast<std::size_t>(parent)].lastChild;
    entry.previous = last;
    entry.next = kNone;
    if (last != kNone) {
        links[static_cast<std::size_t>(last)].next = index;
    } else {
        first = index;
    }

    last = index;
}

void NodeTree::unlink(std::int32_t index) noexcept {
    Link& entry = links[static_cast<std::size_t>(index)];
    const std::int32_t parent = parents[static_cast<std::size_t>(index)];
    std::int32_t& first = parent == kNone ? firstRoot : links[static_cast<std::size_t>(parent)].firstChild;
    std::int32_t& last = parent == kNone ? lastRoot : links[static_cast<std::size_t>(parent)].lastChild;

    if (entry.previous != kNone) {
        links[static_cast<std::size_t>(entry.previous)].next = entry.next;
    } else {
        first = entry.next;
    }

    if (entry.next != kNone) {
        links[static_cast<std::size_t>(entry.next)].previous = entry.previous;
    } else {
        last = entry.previous;
    }

    entry.previous = kNone;
    entry.next = kNone;
}

void NodeTree::relink(std::uint32_t index, std::int32_t parent) {
    unlink(static_cast<std::int32_t>(index));
    link(static_cast<std::int32_t>(index), parent);
    orderChanged = true;
    markChanged(index);
}

// Children go first, and a child that a listener adds to a node on its way out goes too, without a word to the listeners, which would add another one for it and never end. A listener may destroy this node itself, and its slot may then hold a node added since, which stays. The walk keeps its own stack, so a chain of any depth goes without deep recursion, and a listener that destroys other nodes walks above the entries of the walk it interrupts.
void NodeTree::release(std::int32_t index, std::uint64_t lastJoined, core::FailureList* failures) {
    const std::size_t base = releasing.size();
    const StackScope<Releasing> scope(releasing, base);
    releasing.push_back({.index = index, .generation = links[static_cast<std::size_t>(index)].generation});

    while (releasing.size() > base) {
        const Releasing current = releasing.back();
        const auto slot = static_cast<std::size_t>(current.index);
        if (!holds(slot, current.generation)) {
            releasing.pop_back();
            continue;
        }

        const std::int32_t child = links[slot].firstChild;
        if (child != kNone) {
            releasing.push_back({.index = child, .generation = links[static_cast<std::size_t>(child)].generation});
            continue;
        }

        if (!current.announced) {
            releasing.back().announced = true;
            announce(current.index, current.generation, links[slot].joined <= lastJoined, failures);
            continue;
        }

        releasing.pop_back();
        recycle(current.index);
    }
}

// Tells the listeners of the whole tree, then those of the parent, then those of the node and then the components of the node that the node goes. The components hear it also of a node that the listeners do not hear of, since they let go of what they hold.
void NodeTree::announce(std::int32_t index, std::uint32_t generation, bool heard, core::FailureList* failures) {
    const auto slot = static_cast<std::size_t>(index);
    const Node node = handle(index);
    if (heard) {
        tell(destroyed, node, failures);
    }

    if (heard && holds(slot, generation) && parents[slot] != kNone) {
        notify(handle(parents[slot]).getKey(), NodeEvent::ChildRemoved, node, failures);
    }

    if (const auto watched = watchers.find(node.getKey()); heard && watched != watchers.end() && holds(slot, generation) && !watched->second->leaving) {
        const std::shared_ptr<Watchers> held = watched->second;
        const LeavingScope scope(*held);
        tell(held->signals[static_cast<std::size_t>(NodeEvent::Destroyed)], node, failures);
    }

    if (!holds(slot, generation)) {
        return;
    }

    if (failures == nullptr) {
        components.leaveNode(node);
    } else {
        failures->attempt([this, &node] { components.leaveNode(node); });
    }
}

// What ends the components of the node may change the tree, so it runs once the node is gone.
void NodeTree::recycle(std::int32_t index) {
    const auto slot = static_cast<std::size_t>(index);
    const Node node = handle(index);
    components.removeNode(node);
    removed.emit(node);
    watchers.erase(node.getKey());
    unlink(index);
    dropTags(static_cast<std::uint32_t>(index));
    details[slot] = Detail{};
    links[slot] = Link{.generation = links[slot].generation + 1};
    parents[slot] = kNone;
    enabled[slot] = 1;
    freeSlots.push_back(index);
    --count;
    orderChanged = true;
    components.runEndings();
}

bool NodeTree::holds(std::size_t slot, std::uint32_t generation) const noexcept {
    return links[slot].alive && links[slot].generation == generation;
}

// The move keeps the tree as it was when it cannot happen: a cycle, or a place in the world that the new parent cannot hold.
void NodeTree::setParent(std::uint32_t index, std::int32_t parent, bool keepWorld) {
    for (std::int32_t ancestor = parent; ancestor != kNone; ancestor = parents[static_cast<std::size_t>(ancestor)]) {
        if (ancestor == static_cast<std::int32_t>(index)) {
            throw std::invalid_argument("A node cannot move under itself or under one of its descendants.");
        }
    }

    const std::int32_t previous = parents[index];
    const bool wasEnabled = isEnabledAt(static_cast<std::int32_t>(index));
    moveSlot(index, parent, keepWorld);

    // A node that its own parent takes again only becomes its last child, so no listener takes it for one that left.
    if (previous == parent) {
        return;
    }

    const Node node = handle(static_cast<std::int32_t>(index));
    const std::uint64_t left = previous == kNone ? 0 : handle(previous).getKey();
    const std::uint64_t joined = parent == kNone ? 0 : handle(parent).getKey();

    // The components rest or run with the node before the first listener, which may throw.
    const std::size_t base = announcing.size();
    const StackScope<Node> scope(announcing, base);
    if (wasEnabled != isEnabledAt(static_cast<std::int32_t>(index))) {
        turnSubtree(index);
    }

    parentChanged.emit(node);
    notify(node.getKey(), NodeEvent::ParentChanged, node);
    if (previous != kNone) {
        notify(left, NodeEvent::ChildRemoved, node);
    }

    if (parent != kNone) {
        notify(joined, NodeEvent::ChildAdded, node);
    }

    announceEnabled(base);
}

void NodeTree::setEnabled(std::uint32_t index, bool value) {
    if ((enabled[index] != 0) == value) {
        return;
    }

    const bool above = parents[index] == kNone || isEnabledAt(parents[index]);
    enabled[index] = value ? 1 : 0;
    markChanged(index);
    if (above) {
        const std::size_t base = announcing.size();
        const StackScope<Node> scope(announcing, base);
        turnSubtree(index);
        announceEnabled(base);
    }
}

bool NodeTree::isEnabledAt(std::int32_t index) const noexcept {
    for (std::int32_t node = index; node != kNone; node = parents[static_cast<std::size_t>(node)]) {
        if (enabled[static_cast<std::size_t>(node)] == 0) {
            return false;
        }
    }

    return true;
}

// The nodes are gathered before any listener runs, so a listener that changes the tree never disturbs the walk.
void NodeTree::turnSubtree(std::uint32_t index) {
    const bool active = isEnabledAt(static_cast<std::int32_t>(index));
    walk.clear();
    walk.push_back(static_cast<std::int32_t>(index));
    while (!walk.empty()) {
        const std::int32_t node = walk.back();
        walk.pop_back();
        announcing.push_back(handle(node));
        components.setActive(announcing.back(), active);
        for (std::int32_t child = links[static_cast<std::size_t>(node)].lastChild; child != kNone; child = links[static_cast<std::size_t>(child)].previous) {
            if (enabled[static_cast<std::size_t>(child)] != 0) {
                walk.push_back(child);
            }
        }
    }
}

// A node that went before its turn is skipped.
void NodeTree::announceEnabled(std::size_t base) {
    const std::size_t end = announcing.size();
    for (std::size_t place = base; place < end; ++place) {
        const Node node = announcing[place];
        if (!node.isValid()) {
            continue;
        }

        enabledChanged.emit(node);
        notify(node.getKey(), NodeEvent::EnabledChanged, node);
    }
}

void NodeTree::addTag(std::uint32_t index, std::string_view tag) {
    auto found = tagIds.find(tag);
    if (found == tagIds.end()) {
        found = tagIds.emplace(std::string(tag), static_cast<std::uint32_t>(tagNames.size())).first;
        tagNames.emplace_back(tag);
        tagMembers.emplace_back();
    }

    addTagId(index, found->second);
}

void NodeTree::addTagId(std::uint32_t index, std::uint32_t id) {
    Detail& detail = details[index];
    if (std::ranges::find(detail.tags, id, &std::pair<std::uint32_t, std::uint32_t>::first) != detail.tags.end()) {
        return;
    }

    std::vector<std::uint32_t>& members = tagMembers[id];
    detail.tags.emplace_back(id, static_cast<std::uint32_t>(members.size()));
    members.push_back(index);
}

// The tags of a node are a set, so a node whose tags are those of the state keeps them in its order.
void NodeTree::restoreTags(std::uint32_t index, std::span<const std::uint32_t> ids) {
    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& tags = details[index].tags;
    const bool same = tags.size() == ids.size() && std::ranges::all_of(ids, [&tags](std::uint32_t id) { return std::ranges::find(tags, id, &std::pair<std::uint32_t, std::uint32_t>::first) != tags.end(); });
    if (same) {
        return;
    }

    dropTags(index);
    for (const std::uint32_t id : ids) {
        addTagId(index, id);
    }
}

void NodeTree::removeTag(std::uint32_t index, std::string_view tag) {
    const auto found = tagIds.find(tag);
    if (found != tagIds.end()) {
        removeTagId(index, found->second);
    }
}

// The last member of the tag takes the place of the node that leaves, so a removal costs the same however many nodes share the tag.
void NodeTree::removeTagId(std::uint32_t index, std::uint32_t id) noexcept {
    std::vector<std::pair<std::uint32_t, std::uint32_t>>& tags = details[index].tags;
    const auto entry = std::ranges::find(tags, id, &std::pair<std::uint32_t, std::uint32_t>::first);
    if (entry == tags.end()) {
        return;
    }

    std::vector<std::uint32_t>& members = tagMembers[id];
    const std::uint32_t place = entry->second;
    const std::uint32_t last = members.back();
    members[place] = last;
    members.pop_back();
    if (last != index) {
        std::vector<std::pair<std::uint32_t, std::uint32_t>>& lastTags = details[last].tags;
        std::ranges::find(lastTags, id, &std::pair<std::uint32_t, std::uint32_t>::first)->second = place;
    }

    *entry = tags.back();
    tags.pop_back();
}

void NodeTree::dropTags(std::uint32_t index) noexcept {
    std::vector<std::pair<std::uint32_t, std::uint32_t>>& tags = details[index].tags;
    while (!tags.empty()) {
        removeTagId(index, tags.back().first);
    }
}

bool NodeTree::hasTag(std::uint32_t index, std::string_view tag) const {
    const auto found = tagIds.find(tag);
    if (found == tagIds.end()) {
        return false;
    }

    const std::vector<std::pair<std::uint32_t, std::uint32_t>>& tags = details[index].tags;
    return std::ranges::find(tags, found->second, &std::pair<std::uint32_t, std::uint32_t>::first) != tags.end();
}

std::vector<std::string> NodeTree::getTags(std::uint32_t index) const {
    std::vector<std::string> tags;
    for (const auto& [tag, place] : details[index].tags) {
        tags.push_back(tagNames[tag]);
    }

    return tags;
}

std::int32_t NodeTree::findChild(std::int32_t parent, std::string_view name) const {
    std::int32_t child = parent == kNone ? firstRoot : links[static_cast<std::size_t>(parent)].firstChild;
    while (child != kNone && details[static_cast<std::size_t>(child)].name != name) {
        child = links[static_cast<std::size_t>(child)].next;
    }

    return child;
}

std::int32_t NodeTree::findPath(std::int32_t from, std::string_view path) const {
    std::int32_t current = from;
    while (!path.empty()) {
        const std::size_t slash = path.find('/');
        current = findChild(current, path.substr(0, slash));
        if (current == kNone) {
            return kNone;
        }

        path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
    }

    return current;
}

void NodeTree::updateOrder() {
    if (!orderChanged) {
        return;
    }

    order.clear();
    places.resize(links.size());

    // The children of a node go on the stack last to first, so the walk visits them in order.
    walk.clear();
    for (std::int32_t root = lastRoot; root != kNone; root = links[static_cast<std::size_t>(root)].previous) {
        walk.push_back(root);
    }

    while (!walk.empty()) {
        const auto index = static_cast<std::uint32_t>(walk.back());
        walk.pop_back();
        places[index] = static_cast<std::uint32_t>(order.size());
        order.push_back(index);
        for (std::int32_t child = links[index].lastChild; child != kNone; child = links[static_cast<std::size_t>(child)].previous) {
            walk.push_back(child);
        }
    }

    // A subtree is contiguous in the order, so it ends where the last of its descendants ends.
    subtreeEnds.assign(order.size(), 0U);
    for (std::size_t place = order.size(); place-- > 0;) {
        subtreeEnds[place] = std::max(subtreeEnds[place], static_cast<std::uint32_t>(place + 1));
        const std::int32_t parent = parents[order[place]];
        if (parent != kNone) {
            std::uint32_t& end = subtreeEnds[places[static_cast<std::size_t>(parent)]];
            end = std::max(end, subtreeEnds[place]);
        }
    }

    orderChanged = false;
}

void NodeTree::update(core::JobSystem* jobs) {
    refresh(jobs);
}

// A read of a tree that is up to date changes nothing, so the jobs of a frame read the world state of the nodes side by side.
void NodeTree::refresh(core::JobSystem* jobs) {
    if (!orderChanged && dirty.empty()) {
        return;
    }

    checkThread();
    updateOrder();
    chained = 0;
    if (dirty.empty()) {
        return;
    }

    collectRanges();
    updated = 0;
    for (const Range& range : ranges) {
        updated += range.end - range.begin;
    }

    if (trackingMoves) {
        for (const Range& range : ranges) {
            moved.insert(moved.end(), order.begin() + static_cast<std::ptrdiff_t>(range.begin), order.begin() + static_cast<std::ptrdiff_t>(range.end));
        }
    }

    if (jobs == nullptr || updated < kParallelNodes) {
        for (const Range& range : ranges) {
            updateRange(range.begin, range.end);
        }

        return;
    }

    splitRanges();
    // clang-format off
    jobs->parallelFor(0, chunks.size(), 1, [this](std::size_t begin, std::size_t end) {
        for (std::size_t chunk = begin; chunk < end; ++chunk) {
            for (std::size_t piece = chunks[chunk].begin; piece < chunks[chunk].end; ++piece) {
                updateRange(pieces[piece].begin, pieces[piece].end);
            }
        }
    });
    // clang-format on
}

// The nodes stay marked as changed, so the update of the tree still computes their subtrees and tells who follows the moves.
void NodeTree::refreshNode(std::uint32_t index) {
    if (dirty.empty()) {
        return;
    }

    if (chained >= links.size()) {
        refresh(nullptr);
        return;
    }

    checkThread();
    chain.clear();
    std::size_t stale = 0;
    for (auto node = static_cast<std::int32_t>(index); node != kNone; node = parents[static_cast<std::size_t>(node)]) {
        chain.push_back(static_cast<std::uint32_t>(node));
        if (changed[static_cast<std::size_t>(node)] != 0) {
            stale = chain.size();
        }
    }

    chained += chain.size();
    while (stale > 0) {
        updateNode(chain[--stale]);
    }
}

// A few changes among many nodes sort their places, and many changes scan the order, which finds the same subtrees.
void NodeTree::collectRanges() {
    ranges.clear();
    if (dirty.size() * kScanShare >= order.size()) {
        std::size_t place = 0;
        while (place < order.size()) {
            if (changed[order[place]] == 0) {
                ++place;
                continue;
            }

            ranges.push_back({.begin = place, .end = subtreeEnds[place]});
            place = subtreeEnds[place];
        }
    } else {
        dirtyPlaces.clear();
        for (const std::uint32_t index : dirty) {
            if (isAlive(index) && changed[index] != 0) {
                dirtyPlaces.push_back(places[index]);
            }
        }

        std::ranges::sort(dirtyPlaces);
        std::size_t covered = 0;
        for (const std::uint32_t place : dirtyPlaces) {
            if (place < covered) {
                continue;
            }

            covered = subtreeEnds[place];
            ranges.push_back({.begin = place, .end = covered});
        }
    }

    for (const Range& range : ranges) {
        for (std::size_t place = range.begin; place < range.end; ++place) {
            changed[order[place]] = 0;
        }
    }

    dirty.clear();
}

// A range larger than the grain updates its root here and goes on as the subtrees of its children, which need nothing but that root, so even one deep subtree spreads over the workers.
void NodeTree::splitRanges() {
    pieces.clear();
    chunks.clear();
    for (std::size_t next = 0; next < ranges.size(); ++next) {
        const Range range = ranges[next];
        if (range.end - range.begin <= kParallelGrain) {
            pieces.push_back(range);
            continue;
        }

        updateRange(range.begin, range.begin + 1);
        for (std::size_t child = range.begin + 1; child < range.end; child = subtreeEnds[child]) {
            ranges.push_back({.begin = child, .end = subtreeEnds[child]});
        }
    }

    std::size_t first = 0;
    std::size_t nodes = 0;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        nodes += pieces[piece].end - pieces[piece].begin;
        if (nodes >= kParallelGrain || piece + 1 == pieces.size()) {
            chunks.push_back({.begin = first, .end = piece + 1});
            first = piece + 1;
            nodes = 0;
        }
    }
}

void NodeTree::markPlaced(const Placed& node) {
    if (trackingPlaces) {
        placed.push_back(node);
    }

    markChanged(node.slot);
}

void NodeTree::markChanged(std::uint32_t index) {
    if (changed[index] != 0) {
        return;
    }

    changed[index] = 1;
    dirty.push_back(index);
}

void NodeTree::save(State& state) const {
    const std::size_t words = getLocalStateSize();
    state.nodes.resize(count);
    state.local.resize(count * words);
    const std::span<std::uint32_t> local = state.local;
    std::size_t place = 0;
    for (std::int32_t node = firstRoot; node != kNone; node = walkAfter(node)) {
        const auto slot = static_cast<std::uint32_t>(node);
        const Detail& detail = details[slot];
        State::Entry& entry = state.nodes[place];
        entry.index = slot;
        entry.generation = links[slot].generation;
        entry.parent = parents[slot];
        entry.enabled = enabled[slot] != 0;
        entry.name = detail.name;
        if (entry.data != detail.data) {
            entry.data = detail.data;
        }

        entry.origin = detail.origin;

        entry.tags.clear();
        for (const auto& [tag, member] : detail.tags) {
            entry.tags.push_back(tag);
        }

        saveLocal(slot, local.subspan(place * words, words));
        ++place;
    }

    components.saveState(state.components);
    saveTree(state);
    state.generations.resize(slotCount);
    for (std::size_t slot = 0; slot < slotCount; ++slot) {
        state.generations[slot] = links[slot].generation;
    }

    state.freeSlots = freeSlots;
    state.slots = slotCount;
}

void NodeTree::restore(const State& state) {
    checkThread();
    prepareRestore(state);
    placed.clear();
    core::FailureList failures;
    restoreNodes(state, failures);

    const std::size_t words = getLocalStateSize();
    const std::span<const std::uint32_t> local = state.local;
    for (std::size_t place = 0; place < state.nodes.size(); ++place) {
        const State::Entry& entry = state.nodes[place];
        const std::uint32_t slot = entry.index;
        Detail& detail = details[slot];
        if (detail.name != entry.name) {
            detail.name = entry.name;
        }

        if (detail.data != entry.data) {
            detail.data = entry.data;
        }

        detail.origin = entry.origin;

        restoreTags(slot, entry.tags);
        if ((enabled[slot] != 0) != entry.enabled) {
            enabled[slot] = entry.enabled ? 1 : 0;
            markChanged(slot);
        }

        if (restoreLocal(slot, local.subspan(place * words, words))) {
            markChanged(slot);
        }
    }

    // The order of the nodes goes back too when a plugin keeps its components from it.
    failures.attempt([this, &state] { components.restoreState(state.components); });
    restoreTree(state);
    components.runEndings();
    failures.raise();
}

// A state that `save` wrote names every node once, below the slots it counts, with the generation that it keeps for the slot, after its parent.
void NodeTree::prepareRestore(const State& state) {
    const std::size_t words = getLocalStateSize();
    bool fits = state.slots <= links.size() && state.generations.size() == state.slots && state.nodes.size() <= state.slots && state.local.size() == state.nodes.size() * words;
    fits = fits && std::ranges::all_of(state.freeSlots, [&state](std::int32_t slot) { return slot >= 0 && static_cast<std::size_t>(slot) < state.slots; });
    fits = fits && ComponentStore::isWhole(state.components) && std::ranges::all_of(state.components.members, [&state](std::uint32_t slot) { return slot < state.slots; });

    restoring.assign(links.size(), kAbsent);
    for (std::size_t place = 0; fits && place < state.nodes.size(); ++place) {
        const State::Entry& entry = state.nodes[place];
        const bool fresh = entry.index < state.slots && restoring[entry.index] == kAbsent && entry.generation == state.generations[entry.index];
        const bool parented = entry.parent == kNone || (entry.parent >= 0 && static_cast<std::size_t>(entry.parent) < state.slots && restoring[static_cast<std::size_t>(entry.parent)] != kAbsent);
        const bool tagged = std::ranges::all_of(entry.tags, [this](std::uint32_t tag) { return tag < tagNames.size(); });
        fits = fresh && parented && tagged;
        if (fits) {
            restoring[entry.index] = static_cast<std::uint32_t>(place);
        }
    }

    fits = fits && std::ranges::all_of(state.components.members, [this](std::uint32_t slot) { return restoring[slot] != kAbsent; });
    if (!fits) {
        throw std::invalid_argument("The state of the node tree was saved from another tree.");
    }
}

// The nodes of the step under nodes that go move to the roots first, so they stay when those nodes go. The nodes that go tell it to their listeners, and the nodes that a listener adds meanwhile go too. The slots then take the generations of the step, the slots that the tree used since are new again, and the nodes of the step that went come back in their slots.
void NodeTree::restoreNodes(const State& state, core::FailureList& failures) {
    const std::uint64_t lastJoined = joinedCount;
    for (std::size_t slot = 0; slot < links.size(); ++slot) {
        const std::int32_t parent = parents[slot];
        if (isRestored(state, slot) && parent != kNone && !isRestored(state, static_cast<std::size_t>(parent))) {
            relink(static_cast<std::uint32_t>(slot), kNone);
        }
    }

    for (bool going = true; going;) {
        going = false;
        for (std::size_t slot = 0; slot < links.size(); ++slot) {
            const std::int32_t parent = parents[slot];
            if (!links[slot].alive || isRestored(state, slot) || (parent != kNone && !isRestored(state, static_cast<std::size_t>(parent)))) {
                continue;
            }

            release(static_cast<std::int32_t>(slot), lastJoined, &failures);
            going = true;
        }
    }

    for (std::size_t slot = 0; slot < links.size(); ++slot) {
        if (links[slot].alive) {
            continue;
        }

        if (slot < state.slots) {
            links[slot].generation = state.generations[slot];
        } else {
            links[slot] = Link{};
        }
    }

    freeSlots = state.freeSlots;
    slotCount = state.slots;

    // Every node of the step takes its parent and its place among its siblings, in the order of the walk of the state, which puts parents before their children.
    firstRoot = kNone;
    lastRoot = kNone;
    for (const State::Entry& entry : state.nodes) {
        Link& held = links[entry.index];
        if (!held.alive) {
            held.alive = true;
            changed[entry.index] = 0;
            resetSlot(entry.index);
            markChanged(entry.index);
            ++count;
        }

        held.firstChild = kNone;
        held.lastChild = kNone;
        held.next = kNone;
        held.previous = kNone;
    }

    for (const State::Entry& entry : state.nodes) {
        if (parents[entry.index] != entry.parent) {
            markChanged(entry.index);
        }

        link(static_cast<std::int32_t>(entry.index), entry.parent);
    }

    orderChanged = true;
}

bool NodeTree::isRestored(const State& state, std::size_t slot) const noexcept {
    if (slot >= restoring.size() || restoring[slot] == kAbsent || !links[slot].alive) {
        return false;
    }

    return links[slot].generation == state.nodes[restoring[slot]].generation;
}

std::uint64_t NodeTree::computeStateHash() const {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(static_cast<std::uint64_t>(count));
    std::array<std::uint32_t, kMaxLocalWords> words{};
    const std::span<std::uint32_t> local = std::span(words).first(getLocalStateSize());
    for (std::int32_t node = firstRoot; node != kNone; node = walkAfter(node)) {
        const auto slot = static_cast<std::uint32_t>(node);
        const Detail& detail = details[slot];
        hash.mix(slot);
        hash.mix(links[slot].generation);
        hash.mix(static_cast<std::uint64_t>(static_cast<std::int64_t>(parents[slot])));
        hash.mix(enabled[slot] != 0 ? 1U : 0U);
        hash.mix(static_cast<std::uint64_t>(detail.name.size()));
        hash.mix(detail.name);

        // The tags of a node are a set, so each name hashes alone and the hashes add up in any order.
        std::uint64_t tags = 0;
        for (const auto& [tag, member] : detail.tags) {
            core::Fnv1a<std::uint64_t> name;
            name.mix(tagNames[tag]);
            tags += name.getValue();
        }

        hash.mix(static_cast<std::uint64_t>(detail.tags.size()));
        hash.mix(tags);
        mixData(hash, detail.data);
        saveLocal(slot, local);
        for (const std::uint32_t word : local) {
            hash.mix(word);
        }
    }

    components.mixState(hash);
    mixTree(hash);
    hash.mix(static_cast<std::uint64_t>(slotCount));
    for (const std::int32_t slot : freeSlots) {
        hash.mix(static_cast<std::uint64_t>(slot));
    }

    return hash.getValue();
}

void NodeTree::mixData(core::Fnv1a<std::uint64_t>& hash, const core::Json& value) {
    hash.mix(static_cast<std::uint64_t>(value.type()));
    switch (value.type()) {
    case core::Json::value_t::null:
    case core::Json::value_t::discarded:
        break;
    case core::Json::value_t::boolean:
        hash.mix(value.get<bool>() ? 1U : 0U);
        break;
    case core::Json::value_t::number_integer:
        hash.mix(static_cast<std::uint64_t>(value.get<std::int64_t>()));
        break;
    case core::Json::value_t::number_unsigned:
        hash.mix(value.get<std::uint64_t>());
        break;
    case core::Json::value_t::number_float:
        hash.mix(std::bit_cast<std::uint64_t>(value.get<double>()));
        break;
    case core::Json::value_t::string: {
        const std::string& text = value.get_ref<const std::string&>();
        hash.mix(static_cast<std::uint64_t>(text.size()));
        hash.mix(text);
        break;
    }
    case core::Json::value_t::binary:
        hash.mix(static_cast<std::uint64_t>(value.get_binary().size()));
        for (const std::uint8_t byte : value.get_binary()) {
            hash.mix(byte);
        }

        break;
    case core::Json::value_t::array:
        hash.mix(static_cast<std::uint64_t>(value.size()));
        for (const core::Json& item : value) {
            mixData(hash, item);
        }

        break;
    case core::Json::value_t::object:
        hash.mix(static_cast<std::uint64_t>(value.size()));
        for (auto item = value.begin(); item != value.end(); ++item) {
            hash.mix(static_cast<std::uint64_t>(item.key().size()));
            hash.mix(item.key());
            mixData(hash, item.value());
        }

        break;
    }
}

std::int32_t NodeTree::walkAfter(std::int32_t index) const noexcept {
    const std::int32_t child = links[static_cast<std::size_t>(index)].firstChild;
    if (child != kNone) {
        return child;
    }

    for (std::int32_t node = index; node != kNone; node = parents[static_cast<std::size_t>(node)]) {
        const std::int32_t next = links[static_cast<std::size_t>(node)].next;
        if (next != kNone) {
            return next;
        }
    }

    return kNone;
}

void NodeTree::setTrackingMoves(bool value) {
    trackingMoves = value;
    if (!value) {
        moved.clear();
    }
}

void NodeTree::takeMoved(std::vector<std::uint32_t>& value) {
    value.insert(value.end(), moved.begin(), moved.end());
    moved.clear();
}

void NodeTree::setTrackingPlaces(bool value) {
    trackingPlaces = value;
    if (!value) {
        placed.clear();
    }
}

void NodeTree::takePlaced(std::vector<Placed>& value) {
    value.insert(value.end(), placed.begin(), placed.end());
    placed.clear();
}

} // namespace haylen::nodes
