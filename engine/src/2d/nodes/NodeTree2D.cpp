#include "haylen/2d/nodes/NodeTree2D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>

#include "core/JsonColor.hpp"
#include "haylen/core/JsonNumber.hpp"
#include "haylen/math/Math.hpp"
#include "nodes/DescriptionReader.hpp"

namespace haylen::nodes2d {

std::shared_ptr<NodeTree2D> NodeTree2D::create() {
    return std::make_shared<NodeTree2D>(Passkey{});
}

// A node that goes takes its places between the steps along.
NodeTree2D::NodeTree2D(Passkey) {
    removed.connect([this](const nodes::Node& node) { setInterpolating(node.getIndex(), false); });
}

// The components go before the transforms, so a pool that reads its nodes as it goes still finds them.
NodeTree2D::~NodeTree2D() {
    getComponents().clear();
}

Node2D NodeTree2D::add(const NodeProperties2D& properties) {
    return insertNode(kNone, properties);
}

Node2D NodeTree2D::add(const Node2D& parent, const NodeProperties2D& properties) {
    const std::uint32_t index = check(parent);
    const Node2D node = insertNode(static_cast<std::int32_t>(index), properties);
    announceChild(parent, node);
    return node;
}

Node2D NodeTree2D::insertNode(std::int32_t parent, const NodeProperties2D& properties) {
    requireProperties({.node = parent, .added = &properties.name}, properties);
    const std::uint32_t index = insert(parent, {.name = properties.name, .enabled = properties.enabled, .tags = properties.tags, .data = properties.data});
    setLocal(index, properties);
    markChanged(index);
    return nodeAt(static_cast<std::int32_t>(index));
}

// The names are those of the options that a script gives a new node.
void NodeTree2D::requireProperties(const Subject& subject, const NodeProperties2D& properties) const {
    requireFinite(subject, "x", properties.position.x);
    requireFinite(subject, "y", properties.position.y);
    requireFinite(subject, "rotation", properties.rotation);
    requireFinite(subject, "scaleX", properties.scale.x);
    requireFinite(subject, "scaleY", properties.scale.y);
    requireFinite(subject, "color", properties.color);
    requireFinite(subject, "depth", properties.depth);
    requireFinite(subject, "sortOffset", properties.sortOffset);
}

void NodeTree2D::setLocal(std::uint32_t index, const NodeProperties2D& properties) {
    Slot& slot = slots[index];
    slot.position = properties.position;
    slot.rotation = properties.rotation;
    slot.scale = properties.scale;
    slot.color = properties.color;
    slot.visible = properties.visible;
    setInterpolating(index, properties.interpolate);
    slot.layer = properties.layer;
    slot.depth = properties.depth;
    slot.sortOffset = properties.sortOffset;
}

Node2D NodeTree2D::clone(const Node2D& source, const Node2D& parent) {
    return Node2D{NodeTree::clone(source, parent)};
}

Node2D NodeTree2D::find(std::string_view path) const {
    return Node2D{NodeTree::find(path)};
}

std::vector<Node2D> NodeTree2D::getRoots() const {
    std::vector<Node2D> roots;
    for (const nodes::Node& root : NodeTree::getRoots()) {
        roots.push_back(Node2D{root});
    }

    return roots;
}

std::vector<Node2D> NodeTree2D::findTagged(std::string_view tag) const {
    std::vector<Node2D> tagged;
    for (const nodes::Node& node : NodeTree::findTagged(tag)) {
        tagged.push_back(Node2D{node});
    }

    return tagged;
}

Node2D NodeTree2D::findByKey(std::uint64_t nodeKey) const {
    return Node2D{NodeTree::findByKey(nodeKey)};
}

Node2D NodeTree2D::getNodeAt(std::uint32_t index) const {
    return Node2D{NodeTree::getNodeAt(index)};
}

void NodeTree2D::updateRange(std::size_t begin, std::size_t end) noexcept {
    for (std::size_t place = begin; place < end; ++place) {
        updateNode(order[place]);
    }
}

void NodeTree2D::updateNode(std::uint32_t index) noexcept {
    Slot& slot = slots[index];
    WorldState2D& world = slot.world;
    const bool on = enabled[index] != 0;
    const NodePlacement2D shown = getShownPlacement(index);
    const math::Transform2D local = math::Transform2D::compose(shown.position, shown.rotation, shown.scale);
    world.depth = slot.depth;
    world.sortOffset = slot.sortOffset;

    const std::int32_t above = parents[index];
    if (above == kNone) {
        world.transform = local;
        world.color = slot.color;
        world.layer = slot.layer;
        world.enabled = on;
        world.visible = slot.visible && on;
        return;
    }

    const WorldState2D& parent = slots[static_cast<std::size_t>(above)].world;
    world.transform = parent.transform * local;
    world.color = parent.color * slot.color;
    world.layer = parent.layer + slot.layer;
    world.enabled = on && parent.enabled;
    world.visible = slot.visible && world.enabled && parent.visible;
}

void NodeTree2D::beginStep() {
    steps.begin([this](std::uint32_t index) { return getPlacement(index); }, [this](std::uint32_t index) { markChanged(index); });
}

void NodeTree2D::blendSteps(float share) {
    steps.blend(share, [this](std::uint32_t index) { return getPlacement(index); }, [this](std::uint32_t index) { markChanged(index); });
}

NodePlacement2D NodeTree2D::getPlacement(std::uint32_t index) const noexcept {
    const Slot& slot = slots[index];
    return {.position = slot.position, .rotation = slot.rotation, .scale = slot.scale};
}

NodePlacement2D NodeTree2D::getShownPlacement(std::uint32_t index) const noexcept {
    const NodePlacement2D local = getPlacement(index);
    return slots[index].interpolate ? steps.getShown(index, local) : local;
}

void NodeTree2D::setInterpolating(std::uint32_t index, bool value) {
    if (slots[index].interpolate == value) {
        return;
    }

    slots[index].interpolate = value;
    if (value) {
        steps.add(index);
    } else {
        steps.remove(index);
    }
}

void NodeTree2D::writeTransforms(std::span<const Node2D> nodes, std::span<const float> values) {
    checkThread();
    if (values.size() < nodes.size() * kTransformFloats) {
        throw std::invalid_argument("The transforms of 2D nodes take three floats for each node: x, y and rotation.");
    }

    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const Subject subject{.node = static_cast<std::int32_t>(check(nodes[place]))};
        const std::span<const float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        requireFinite(subject, "position", math::Vec2{node[0], node[1]});
        requireFinite(subject, "rotation", node[2]);
    }

    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const std::uint32_t index = nodes[place].getIndex();
        const std::span<const float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        Slot& slot = slots[index];
        slot.position = {node[0], node[1]};
        slot.rotation = node[2];
        markPlaced({.slot = index, .position = true, .rotation = true});
    }
}

void NodeTree2D::readWorldTransforms(std::span<const Node2D> nodes, std::span<float> values) {
    if (values.size() < nodes.size() * kTransformFloats) {
        throw std::invalid_argument("The transforms of 2D nodes take three floats for each node: x, y and rotation.");
    }

    refresh(nullptr);
    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const NodePlacement2D placement = NodePlacement2D::of(slots[check(nodes[place])].world.transform);
        const std::span<float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        node[0] = placement.position.x;
        node[1] = placement.position.y;
        node[2] = placement.rotation;
    }
}

void NodeTree2D::saveLocal(std::uint32_t index, std::span<std::uint32_t> words) const noexcept {
    const Slot& slot = slots[index];
    words[0] = std::bit_cast<std::uint32_t>(slot.position.x);
    words[1] = std::bit_cast<std::uint32_t>(slot.position.y);
    words[2] = std::bit_cast<std::uint32_t>(slot.rotation);
    words[3] = std::bit_cast<std::uint32_t>(slot.scale.x);
    words[4] = std::bit_cast<std::uint32_t>(slot.scale.y);
    words[5] = std::bit_cast<std::uint32_t>(slot.color.r);
    words[6] = std::bit_cast<std::uint32_t>(slot.color.g);
    words[7] = std::bit_cast<std::uint32_t>(slot.color.b);
    words[8] = std::bit_cast<std::uint32_t>(slot.color.a);
    words[9] = std::bit_cast<std::uint32_t>(slot.layer);
    words[10] = std::bit_cast<std::uint32_t>(slot.depth);
    words[11] = std::bit_cast<std::uint32_t>(slot.sortOffset);
    words[12] = (slot.visible ? kVisibleFlag : 0U) | (slot.interpolate ? kInterpolateFlag : 0U);
}

bool NodeTree2D::restoreLocal(std::uint32_t index, std::span<const std::uint32_t> words) {
    std::array<std::uint32_t, kLocalWords> current{};
    saveLocal(index, current);
    if (std::ranges::equal(current, words)) {
        return false;
    }

    Slot& slot = slots[index];
    slot.position = {std::bit_cast<float>(words[0]), std::bit_cast<float>(words[1])};
    slot.rotation = std::bit_cast<float>(words[2]);
    slot.scale = {std::bit_cast<float>(words[3]), std::bit_cast<float>(words[4])};
    slot.color = {.r = std::bit_cast<float>(words[5]), .g = std::bit_cast<float>(words[6]), .b = std::bit_cast<float>(words[7]), .a = std::bit_cast<float>(words[8])};
    slot.layer = std::bit_cast<int>(words[9]);
    slot.depth = std::bit_cast<float>(words[10]);
    slot.sortOffset = std::bit_cast<float>(words[11]);
    slot.visible = (words[12] & kVisibleFlag) != 0;
    setInterpolating(index, (words[12] & kInterpolateFlag) != 0);
    return true;
}

void NodeTree2D::resetSlot(std::uint32_t index) {
    if (index >= slots.size()) {
        slots.resize(index + 1);
    }

    slots[index] = Slot{};
}

void NodeTree2D::copySlot(std::uint32_t source, std::uint32_t copy) {
    const Slot& from = slots[source];
    Slot& to = slots[copy];
    to.position = from.position;
    to.rotation = from.rotation;
    to.scale = from.scale;
    to.color = from.color;
    to.visible = from.visible;
    setInterpolating(copy, from.interpolate);
    to.layer = from.layer;
    to.depth = from.depth;
    to.sortOffset = from.sortOffset;
}

// A node that keeps its place in the world reads its world transform and the transform of the new parent before it moves, and throws then when the parent cannot hold that place.
void NodeTree2D::moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) {
    if (!keepWorld) {
        relink(index, parent);
        steps.settle(index);
        return;
    }

    refreshNode(index);
    if (parent != kNone) {
        refreshNode(static_cast<std::uint32_t>(parent));
    }

    if (parent != kNone && !slots[static_cast<std::size_t>(parent)].world.transform.isInvertible()) {
        throw std::invalid_argument("A node cannot keep its place in the world under a parent scaled to nothing.");
    }

    const NodePlacement2D placement = getPlacementUnder(index, parent);
    relink(index, parent);
    steps.settle(index);

    Slot& slot = slots[index];
    slot.position = placement.position;
    slot.rotation = placement.rotation;
    slot.scale = placement.scale;
    markChanged(index);
}

Node2D NodeTree2D::nodeAt(std::int32_t index) const {
    return Node2D{handle(index)};
}

math::Transform2D NodeTree2D::getInverseOf(std::int32_t parent) const {
    if (parent == kNone) {
        return {};
    }

    const math::Transform2D& world = slots[static_cast<std::size_t>(parent)].world.transform;
    if (!world.isInvertible()) {
        throw std::invalid_argument("A node under a parent scaled to nothing has no local transform for a world transform.");
    }

    return world.getInverse();
}

void NodeTree2D::setWorldPosition(std::uint32_t index, math::Vec2 value) {
    const Subject subject{.node = static_cast<std::int32_t>(index)};
    requireFinite(subject, "worldPosition", value);
    const math::Vec2 position = getInverseOf(parents[index]).apply(value);
    requireFinite(subject, "position", position);
    slots[index].position = position;
    markPlaced({.slot = index, .position = true});
}

// The rotation of a node is the direction of its right side, which a scale mirrored along `x` turns around.
void NodeTree2D::setWorldRotation(std::uint32_t index, float value) {
    const Subject subject{.node = static_cast<std::int32_t>(index)};
    requireFinite(subject, "worldRotation", value);
    const float rotation = getInverseOf(parents[index]).applyVector({math::Math::cos(value), math::Math::sin(value)}).getAngle();
    requireFinite(subject, "rotation", rotation);
    Slot& slot = slots[index];
    slot.rotation = rotation;
    if (slot.scale.x < 0.0F) {
        slot.rotation = math::Math::wrapAngle(slot.rotation + math::Math::kPi);
    }

    markPlaced({.slot = index, .rotation = true});
}

// The local transform drops the shear that the parent would give the world transform. A turn of half a circle with both scales negated is the same transform, so the node keeps the sign of its scale along `y`, and a node mirrored along `x` stays upright.
NodePlacement2D NodeTree2D::getPlacementUnder(std::uint32_t index, std::int32_t parent) const {
    const Slot& slot = slots[index];
    NodePlacement2D placement = NodePlacement2D::of(getInverseOf(parent) * slot.world.transform);
    if ((slot.scale.y < 0.0F) != (placement.scale.y < 0.0F)) {
        placement.rotation = math::Math::wrapAngle(placement.rotation + math::Math::kPi);
        placement.scale = placement.scale * -1.0F;
    }

    const Subject subject{.node = static_cast<std::int32_t>(index)};
    requireFinite(subject, "position", placement.position);
    requireFinite(subject, "rotation", placement.rotation);
    requireFinite(subject, "scale", placement.scale);
    return placement;
}

NodeProperties2D NodeTree2D::readProperties(const core::Json& description, std::string_view path) {
    using nodes::DescriptionReader;
    return {
        .position = {DescriptionReader::number(description, "x", 0.0F, path), DescriptionReader::number(description, "y", 0.0F, path)},
        .rotation = DescriptionReader::number(description, "rotation", 0.0F, path),
        .scale = {DescriptionReader::number(description, "scaleX", 1.0F, path), DescriptionReader::number(description, "scaleY", 1.0F, path)},
        .color = DescriptionReader::color(description, "color", math::Color::white(), path),
        .visible = DescriptionReader::flag(description, "visible", true, path),
        .layer = DescriptionReader::integer(description, "layer", 0, path),
        .depth = DescriptionReader::number(description, "depth", 0.0F, path),
        .sortOffset = DescriptionReader::number(description, "sortOffset", 0.0F, path),
        .interpolate = DescriptionReader::flag(description, "interpolate", false, path),
    };
}

void NodeTree2D::checkLocal(const core::Json& description, std::string_view path) const {
    static_cast<void>(readProperties(description, path));
}

void NodeTree2D::readLocal(std::uint32_t index, const core::Json& description) {
    setLocal(index, readProperties(description, {}));
}

void NodeTree2D::writeLocal(std::uint32_t index, core::Json& description, const core::Json& base) const {
    const Slot& slot = slots[index];
    const NodeProperties2D before = readProperties(base, {});
    // clang-format off
    const auto put = [&description](std::string_view field, float value, float held) {
        if (value != held) {
            description[std::string(field)] = core::JsonNumber::fromFloat(value);
        }
    };
    // clang-format on
    put("x", slot.position.x, before.position.x);
    put("y", slot.position.y, before.position.y);
    put("rotation", slot.rotation, before.rotation);
    put("scaleX", slot.scale.x, before.scale.x);
    put("scaleY", slot.scale.y, before.scale.y);
    if (slot.color != before.color) {
        description["color"] = core::JsonColor::write(slot.color);
    }

    if (slot.visible != before.visible) {
        description["visible"] = slot.visible;
    }

    if (slot.layer != before.layer) {
        description["layer"] = slot.layer;
    }

    put("depth", slot.depth, before.depth);
    put("sortOffset", slot.sortOffset, before.sortOffset);
    if (slot.interpolate != before.interpolate) {
        description["interpolate"] = slot.interpolate;
    }
}

} // namespace haylen::nodes2d
