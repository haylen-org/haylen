#include "haylen/3d/nodes/NodeTree3D.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <utility>

#include "haylen/core/JobSystem.hpp"

namespace haylen::nodes3d {

std::shared_ptr<NodeTree3D> NodeTree3D::create() {
    return std::make_shared<NodeTree3D>(Passkey{});
}

// The components go before the transforms, so a pool that reads its nodes as it goes still finds them.
NodeTree3D::~NodeTree3D() {
    getComponents().clear();
}

Node3D NodeTree3D::add(const NodeProperties3D& properties) {
    return insertNode(kNone, properties);
}

Node3D NodeTree3D::add(const Node3D& parent, const NodeProperties3D& properties) {
    const std::uint32_t index = check(parent);
    const Node3D node = insertNode(static_cast<std::int32_t>(index), properties);
    announceChild(parent, node);
    return node;
}

Node3D NodeTree3D::insertNode(std::int32_t parent, const NodeProperties3D& properties) {
    const math::Quat rotation = properties.rotation.getNormalized();
    const std::uint32_t index = insert(parent, {.name = properties.name, .enabled = properties.enabled, .tags = properties.tags, .data = properties.data});
    Slot& slot = slots[index];
    slot.position = properties.position;
    slot.rotation = rotation;
    slot.scale = properties.scale;
    slot.layers = properties.layers;
    slot.renderOrder = properties.renderOrder;
    slot.inheritance = properties.inheritance;
    slot.visible = properties.visible;
    slot.isStatic = properties.isStatic;
    slot.frustumCulling = properties.frustumCulling;
    markChanged(index);
    return nodeAt(static_cast<std::int32_t>(index));
}

Node3D NodeTree3D::clone(const Node3D& source, const Node3D& parent) {
    return Node3D{NodeTree::clone(source, parent)};
}

Node3D NodeTree3D::find(std::string_view path) const {
    return Node3D{NodeTree::find(path)};
}

std::vector<Node3D> NodeTree3D::getRoots() const {
    std::vector<Node3D> roots;
    for (const nodes::Node& root : NodeTree::getRoots()) {
        roots.push_back(Node3D{root});
    }

    return roots;
}

std::vector<Node3D> NodeTree3D::findTagged(std::string_view tag) const {
    std::vector<Node3D> tagged;
    for (const nodes::Node& node : NodeTree::findTagged(tag)) {
        tagged.push_back(Node3D{node});
    }

    return tagged;
}

Node3D NodeTree3D::findByKey(std::uint64_t key) const {
    return Node3D{NodeTree::findByKey(key)};
}

void NodeTree3D::update(core::JobSystem* jobs) {
    refresh(jobs);
}

void NodeTree3D::refresh(core::JobSystem* jobs) {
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
void NodeTree3D::collectRanges() {
    ranges.clear();
    if (dirty.size() * kScanShare >= order.size()) {
        std::size_t place = 0;
        while (place < order.size()) {
            if (!slots[order[place]].changed) {
                ++place;
                continue;
            }

            ranges.push_back({.begin = place, .end = subtreeEnds[place]});
            place = subtreeEnds[place];
        }
    } else {
        dirtyPlaces.clear();
        for (const std::uint32_t index : dirty) {
            if (isAlive(index) && slots[index].changed) {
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

    dirty.clear();
}

// A range larger than the grain updates its root here and goes on as the subtrees of its children, which need nothing but that root, so even one deep subtree spreads over the workers.
void NodeTree3D::splitRanges() {
    pieces.clear();
    chunks.clear();
    for (std::size_t next = 0; next < ranges.size(); ++next) {
        const Range range = ranges[next];
        if (range.end - range.begin <= kParallelGrain) {
            pieces.push_back(range);
            continue;
        }

        updateNode(order[range.begin]);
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

void NodeTree3D::updateRange(std::size_t begin, std::size_t end) noexcept {
    for (std::size_t place = begin; place < end; ++place) {
        updateNode(order[place]);
    }
}

// A node that takes every part of its parent multiplies the matrices, which keeps the shear of a parent scaled differently on each axis. One that leaves a part out builds its matrix from the parts it takes.
void NodeTree3D::updateNode(std::uint32_t index) noexcept {
    Slot& slot = slots[index];
    const bool on = enabled[index] != 0;
    const std::int32_t above = parents[index];
    slot.changed = false;
    if (above == kNone) {
        slot.world = math::Mat4::compose(slot.position, slot.rotation, slot.scale);
        slot.worldRotation = slot.rotation;
        slot.worldScale = slot.scale;
        slot.worldEnabled = on;
        slot.worldVisible = slot.visible && on;
        return;
    }

    const Slot& parent = slots[static_cast<std::size_t>(above)];
    slot.worldEnabled = on && parent.worldEnabled;
    slot.worldVisible = slot.visible && slot.worldEnabled && parent.worldVisible;
    slot.worldRotation = slot.inheritance.rotation ? parent.worldRotation * slot.rotation : slot.rotation;
    slot.worldScale = slot.inheritance.scale ? parent.worldScale * slot.scale : slot.scale;
    if (slot.inheritance.isFull()) {
        slot.world = parent.world * math::Mat4::compose(slot.position, slot.rotation, slot.scale);
        return;
    }

    const math::Vec3 position = slot.inheritance.position ? parent.world.apply(slot.position) : slot.position;
    slot.world = math::Mat4::compose(position, slot.worldRotation, slot.worldScale);
}

void NodeTree3D::setTrackingMoves(bool value) {
    trackingMoves = value;
    if (!value) {
        moved.clear();
    }
}

void NodeTree3D::takeMoved(std::vector<std::uint32_t>& value) {
    value.insert(value.end(), moved.begin(), moved.end());
    moved.clear();
}

void NodeTree3D::writeTransforms(std::span<const Node3D> nodes, std::span<const float> values) {
    if (values.size() < nodes.size() * kTransformFloats) {
        throw std::invalid_argument("Node3D transforms take seven floats for each node.");
    }

    for (std::size_t place = 0; place < nodes.size(); ++place) {
        (void)check(nodes[place]);
        const std::span<const float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        (void)math::Quat{node[3], node[4], node[5], node[6]}.getNormalized();
    }

    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const std::uint32_t index = nodes[place].getIndex();
        const std::span<const float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        Slot& slot = slots[index];
        slot.position = {node[0], node[1], node[2]};
        slot.rotation = math::Quat{node[3], node[4], node[5], node[6]}.getNormalized();
        markChanged(index);
    }
}

void NodeTree3D::readTransforms(std::span<const Node3D> nodes, std::span<float> values) {
    if (values.size() < nodes.size() * kTransformFloats) {
        throw std::invalid_argument("Node3D transforms take seven floats for each node.");
    }

    refresh(nullptr);
    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const Slot& slot = slots[check(nodes[place])];
        const math::Vec3 position = slot.world.getTranslation();
        const std::span<float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        node[0] = position.x;
        node[1] = position.y;
        node[2] = position.z;
        node[3] = slot.worldRotation.x;
        node[4] = slot.worldRotation.y;
        node[5] = slot.worldRotation.z;
        node[6] = slot.worldRotation.w;
    }
}

void NodeTree3D::resetSlot(std::uint32_t index) {
    if (index >= slots.size()) {
        slots.resize(index + 1);
    }

    slots[index] = Slot{};
}

void NodeTree3D::copySlot(std::uint32_t source, std::uint32_t copy) {
    const Slot& from = slots[source];
    Slot& to = slots[copy];
    to.position = from.position;
    to.rotation = from.rotation;
    to.scale = from.scale;
    to.layers = from.layers;
    to.renderOrder = from.renderOrder;
    to.inheritance = from.inheritance;
    to.visible = from.visible;
    to.isStatic = from.isStatic;
    to.frustumCulling = from.frustumCulling;
}

// A node that keeps its place in the world reads its world state and the state of the new parent before it moves, and throws then when the parent cannot hold that place.
void NodeTree3D::moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) {
    if (keepWorld) {
        refresh(nullptr);
    }

    const Slot& moving = slots[index];
    const math::Vec3 worldPosition = moving.world.getTranslation();
    const math::Quat worldRotation = moving.worldRotation;
    const math::Vec3 worldScale = moving.worldScale;
    if (keepWorld && parent != kNone) {
        const Slot& holder = slots[static_cast<std::size_t>(parent)];
        if ((moving.inheritance.position && !holder.world.isInvertible()) || (moving.inheritance.scale && (holder.worldScale.x == 0.0F || holder.worldScale.y == 0.0F || holder.worldScale.z == 0.0F))) {
            throw std::invalid_argument("A node cannot keep its place in the world under a parent scaled to nothing.");
        }
    }

    relink(index, parent);
    if (keepWorld) {
        setWorldPosition(index, worldPosition);
        setWorldRotation(index, worldRotation);
        setWorldScale(index, worldScale);
    }
}

void NodeTree3D::markChanged(std::uint32_t index) {
    Slot& slot = slots[index];
    if (slot.changed) {
        return;
    }

    slot.changed = true;
    dirty.push_back(index);
}

Node3D NodeTree3D::nodeAt(std::int32_t index) const {
    return Node3D{handle(index)};
}

// The setters of world parts expect the parent to be up to date, and a part that the node does not inherit is its world part already.
void NodeTree3D::setWorldPosition(std::uint32_t index, math::Vec3 value) {
    Slot& slot = slots[index];
    const std::int32_t parent = parents[index];
    if (parent == kNone || !slot.inheritance.position) {
        slot.position = value;
        markChanged(index);
        return;
    }

    const math::Mat4& parentWorld = slots[static_cast<std::size_t>(parent)].world;
    if (!parentWorld.isInvertible()) {
        throw std::invalid_argument("A node under a parent scaled to nothing has no local position for a world position.");
    }

    slot.position = parentWorld.getAffineInverse().apply(value);
    markChanged(index);
}

void NodeTree3D::setWorldRotation(std::uint32_t index, math::Quat value) {
    Slot& slot = slots[index];
    const math::Quat rotation = value.getNormalized();
    const std::int32_t parent = parents[index];
    if (parent == kNone || !slot.inheritance.rotation) {
        slot.rotation = rotation;
        markChanged(index);
        return;
    }

    slot.rotation = (slots[static_cast<std::size_t>(parent)].worldRotation.getInverse() * rotation).getNormalized();
    markChanged(index);
}

void NodeTree3D::setWorldScale(std::uint32_t index, math::Vec3 value) {
    Slot& slot = slots[index];
    const std::int32_t parent = parents[index];
    slot.scale = parent == kNone || !slot.inheritance.scale ? value : value / slots[static_cast<std::size_t>(parent)].worldScale;
    markChanged(index);
}

} // namespace haylen::nodes3d
