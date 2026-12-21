#include "haylen/nodes/NodeTree.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/JobSystem.hpp"

namespace haylen::nodes {

std::uint32_t NodeTree::insert(std::int32_t parent, const CommonProperties& properties) {
    if (count >= kMaxNodes) {
        throw std::length_error("A node tree holds at most 16777216 nodes.");
    }

    const std::int32_t index = allocate();
    const auto slot = static_cast<std::uint32_t>(index);
    enabled[slot] = properties.enabled ? 1 : 0;
    Detail& detail = details[slot];
    detail.name = properties.name;
    detail.data = properties.data;
    link(index, parent);
    ++count;
    orderChanged = true;

    for (const std::string& tag : properties.tags) {
        addTag(slot, tag);
    }

    return slot;
}

// The copy reads the whole subtree before it adds a node, so a parent inside the subtree never takes part of its own copy, and no listener runs until the copy is complete.
Node NodeTree::clone(const Node& source, const Node& parent) {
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
        const std::uint32_t index = insert(under, {.name = name, .enabled = enabled[copy.source] != 0, .tags = tags, .data = data});
        copySlot(copy.source, index);
        markChanged(index);
        made.emplace_back(handle(static_cast<std::int32_t>(copy.source)), handle(static_cast<std::int32_t>(index)));
    }

    for (const auto& [original, copied] : made) {
        components.copyNode(original, copied);
    }

    const Node result = made.front().second;
    if (target != kNone) {
        notify(parent.getKey(), NodeEvent::ChildAdded, result);
    }

    for (const auto& [original, copied] : made) {
        cloned.emit(original, copied);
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

Node NodeTree::findByKey(std::uint64_t key) const {
    const auto slot = static_cast<std::uint32_t>(key & 0xFFFFFFFFU);
    const auto generation = static_cast<std::uint32_t>(key >> 32U);
    if (slot >= links.size() || !holds(slot, generation)) {
        return {};
    }

    return handle(static_cast<std::int32_t>(slot));
}

Node NodeTree::getNodeAt(std::uint32_t index) const {
    if (index >= links.size() || !links[index].alive) {
        return {};
    }

    return handle(static_cast<std::int32_t>(index));
}

void NodeTree::clear() {
    while (firstRoot != kNone) {
        release(firstRoot);
    }
}

core::Connection NodeTree::on(const Node& node, NodeEvent event, core::Signal<const Node&>::Slot slot, core::Signal<const Node&>::Options options) {
    (void)check(node);
    std::shared_ptr<Watchers>& watcher = watchers[node.getKey()];
    if (!watcher) {
        watcher = std::make_shared<Watchers>();
    }

    return watcher->signals[static_cast<std::size_t>(event)].connect(std::move(slot), std::move(options));
}

void NodeTree::notify(std::uint64_t key, NodeEvent event, const Node& subject) {
    const auto found = watchers.find(key);
    if (found == watchers.end()) {
        return;
    }

    const std::shared_ptr<Watchers> held = found->second;
    held->signals[static_cast<std::size_t>(event)].emit(subject);
}

void NodeTree::announceChild(const Node& parent, const Node& child) {
    notify(parent.getKey(), NodeEvent::ChildAdded, child);
}

std::uint32_t NodeTree::check(const Node& node) const {
    if (node.tree.lock().get() != this) {
        throw std::logic_error("The node belongs to another tree.");
    }

    if (node.index >= links.size() || !holds(node.index, node.generation)) {
        throw std::logic_error("The node was destroyed.");
    }

    return node.index;
}

Node NodeTree::handle(std::int32_t index) const {
    const auto slot = static_cast<std::uint32_t>(index);
    return {std::const_pointer_cast<NodeTree>(shared_from_this()), slot, links[slot].generation};
}

std::int32_t NodeTree::allocate() {
    std::int32_t index = 0;
    if (!freeSlots.empty()) {
        index = freeSlots.back();
        freeSlots.pop_back();
    } else {
        index = static_cast<std::int32_t>(links.size());
        links.emplace_back();
        details.emplace_back();
        parents.push_back(kNone);
        enabled.push_back(1);
        changed.push_back(0);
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

// Children go first, and a listener that adds a child to a node on its way out sees that child go too. A listener may destroy this node itself, and its slot may then hold a node added since, which stays. The walk keeps its own stack, so a chain of any depth goes without deep recursion, and a listener that destroys other nodes walks above the entries of the walk it interrupts.
void NodeTree::release(std::int32_t index) {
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
            announce(current.index, current.generation);
            continue;
        }

        releasing.pop_back();
        recycle(current.index);
    }
}

// Tells the listeners of the whole tree, then those of the parent and then those of the node that the node goes.
void NodeTree::announce(std::int32_t index, std::uint32_t generation) {
    const auto slot = static_cast<std::size_t>(index);
    const Node node = handle(index);
    destroyed.emit(node);

    if (holds(slot, generation) && parents[slot] != kNone) {
        notify(handle(parents[slot]).getKey(), NodeEvent::ChildRemoved, node);
    }

    if (const auto watched = watchers.find(node.getKey()); watched != watchers.end() && holds(slot, generation)) {
        const std::shared_ptr<Watchers> held = std::move(watched->second);
        watchers.erase(watched);
        held->signals[static_cast<std::size_t>(NodeEvent::Destroyed)].emit(node);
    }
}

void NodeTree::recycle(std::int32_t index) {
    const auto slot = static_cast<std::size_t>(index);
    const Node node = handle(index);
    components.removeNode(node);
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

    const Node node = handle(static_cast<std::int32_t>(index));
    const std::uint64_t left = previous == kNone ? 0 : handle(previous).getKey();
    const std::uint64_t joined = parent == kNone ? 0 : handle(parent).getKey();
    const bool nowEnabled = isEnabledAt(static_cast<std::int32_t>(index));
    parentChanged.emit(node);
    notify(node.getKey(), NodeEvent::ParentChanged, node);
    if (previous != kNone) {
        notify(left, NodeEvent::ChildRemoved, node);
    }

    if (parent != kNone) {
        notify(joined, NodeEvent::ChildAdded, node);
    }

    if (wasEnabled != nowEnabled && node.isValid()) {
        announceEnabled(index);
    }
}

void NodeTree::setEnabled(std::uint32_t index, bool value) {
    if ((enabled[index] != 0) == value) {
        return;
    }

    const bool above = parents[index] == kNone || isEnabledAt(parents[index]);
    enabled[index] = value ? 1 : 0;
    markChanged(index);
    if (above) {
        announceEnabled(index);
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

// The nodes that change are gathered before any listener runs, so a listener that changes the tree never disturbs the walk, and a node that went before its turn is skipped.
void NodeTree::announceEnabled(std::uint32_t index) {
    const std::size_t base = announcing.size();
    const StackScope<Node> scope(announcing, base);
    walk.clear();
    walk.push_back(static_cast<std::int32_t>(index));
    while (!walk.empty()) {
        const std::int32_t node = walk.back();
        walk.pop_back();
        announcing.push_back(handle(node));
        for (std::int32_t child = links[static_cast<std::size_t>(node)].lastChild; child != kNone; child = links[static_cast<std::size_t>(child)].previous) {
            if (enabled[static_cast<std::size_t>(child)] != 0) {
                walk.push_back(child);
            }
        }
    }

    const std::size_t end = announcing.size();
    for (std::size_t place = base; place < end; ++place) {
        const Node node = announcing[place];
        if (!node.isValid()) {
            continue;
        }

        components.setActive(node, isEnabledAt(static_cast<std::int32_t>(node.index)));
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

    const std::uint32_t id = found->second;
    Detail& detail = details[index];
    if (std::ranges::find(detail.tags, id, &std::pair<std::uint32_t, std::uint32_t>::first) != detail.tags.end()) {
        return;
    }

    std::vector<std::uint32_t>& members = tagMembers[id];
    detail.tags.emplace_back(id, static_cast<std::uint32_t>(members.size()));
    members.push_back(index);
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
    const std::uint32_t moved = members.back();
    members[place] = moved;
    members.pop_back();
    if (moved != index) {
        std::vector<std::pair<std::uint32_t, std::uint32_t>>& movedTags = details[moved].tags;
        std::ranges::find(movedTags, id, &std::pair<std::uint32_t, std::uint32_t>::first)->second = place;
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

void NodeTree::refresh(core::JobSystem* jobs) {
    updateOrder();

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

void NodeTree::markChanged(std::uint32_t index) {
    if (changed[index] != 0) {
        return;
    }

    changed[index] = 1;
    dirty.push_back(index);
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

} // namespace haylen::nodes
