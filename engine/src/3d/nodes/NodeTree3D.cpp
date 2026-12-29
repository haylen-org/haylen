#include "haylen/3d/nodes/NodeTree3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <string>

#include "haylen/core/JsonNumber.hpp"
#include "nodes/DescriptionReader.hpp"

namespace haylen::nodes3d {

std::shared_ptr<NodeTree3D> NodeTree3D::create() {
    return std::make_shared<NodeTree3D>(Passkey{});
}

// A node that goes takes its places between the steps along.
NodeTree3D::NodeTree3D(Passkey) {
    removed.connect([this](const nodes::Node& node) { setInterpolating(node.getIndex(), false); });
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
    requirePlacement({.node = parent, .added = &properties.name}, {.position = properties.position, .rotation = properties.rotation, .scale = properties.scale});
    const std::uint32_t index = insert(parent, {.name = properties.name, .enabled = properties.enabled, .tags = properties.tags, .data = properties.data});
    setLocal(index, properties);
    slots[index].rotation = properties.rotation.getNormalized();
    markChanged(index);
    return nodeAt(static_cast<std::int32_t>(index));
}

void NodeTree3D::requireRotation(const Subject& subject, std::string_view property, const math::Quat& value) const {
    const float length = value.getLengthSquared();
    if (!std::isfinite(length) || length == 0.0F) {
        refuse(subject, property, "a rotation of finite numbers with a length", std::array{value.x, value.y, value.z, value.w});
    }
}

void NodeTree3D::requirePlacement(const Subject& subject, const math::Transform3D& value) const {
    requireFinite(subject, "position", value.position);
    requireRotation(subject, "rotation", value.rotation);
    requireFinite(subject, "scale", value.scale);
}

void NodeTree3D::setLocal(std::uint32_t index, const NodeProperties3D& properties) {
    Slot& slot = slots[index];
    slot.position = properties.position;
    slot.rotation = properties.rotation;
    slot.scale = properties.scale;
    slot.layers = properties.layers;
    slot.renderOrder = properties.renderOrder;
    slot.inheritance = properties.inheritance;
    slot.visible = properties.visible;
    setInterpolating(index, properties.interpolate);
    slot.isStatic = properties.isStatic;
    slot.frustumCulling = properties.frustumCulling;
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

Node3D NodeTree3D::findByKey(std::uint64_t nodeKey) const {
    return Node3D{NodeTree::findByKey(nodeKey)};
}

void NodeTree3D::updateRange(std::size_t begin, std::size_t end) noexcept {
    for (std::size_t place = begin; place < end; ++place) {
        updateNode(order[place]);
    }
}

// A node that takes every part of its parent multiplies the matrices, which keeps the shear of a parent scaled differently on each axis. One that leaves a part out builds its matrix from the parts it takes.
void NodeTree3D::updateNode(std::uint32_t index) noexcept {
    Slot& slot = slots[index];
    const math::Transform3D shown = getShownPlacement(index);
    const bool on = enabled[index] != 0;
    const std::int32_t above = parents[index];
    if (above == kNone) {
        slot.world = shown.toMatrix();
        placeInWorld(slot, shown);
        slot.worldEnabled = on;
        slot.worldVisible = slot.visible && on;
        return;
    }

    const Slot& parent = slots[static_cast<std::size_t>(above)];
    slot.worldEnabled = on && parent.worldEnabled;
    slot.worldVisible = slot.visible && slot.worldEnabled && parent.worldVisible;
    placeInWorld(slot, {
                           .rotation = slot.inheritance.rotation ? parent.worldRotation * mirrorUnder(index, shown.rotation) : shown.rotation,
                           .scale = slot.inheritance.scale ? parent.worldScale * shown.scale : shown.scale,
                       });
    if (slot.inheritance.isFull()) {
        slot.world = parent.world * shown.toMatrix();
        return;
    }

    const math::Vec3 position = slot.inheritance.position ? parent.world.apply(shown.position) : shown.position;
    slot.world = math::Mat4::compose(position, slot.worldRotation, slot.worldScale);
}

void NodeTree3D::placeInWorld(Slot& slot, const math::Transform3D& placed) noexcept {
    const math::Transform3D folded = placed.foldMirrors();
    slot.worldRotation = folded.rotation;
    slot.worldScale = folded.scale;
}

math::Quat NodeTree3D::mirrorUnder(std::uint32_t index, math::Quat rotation) const noexcept {
    const math::Vec3 scale = slots[static_cast<std::size_t>(parents[index])].worldScale;
    if (!std::signbit(scale.x) || !slots[index].inheritance.scale) {
        return rotation;
    }

    return (math::Transform3D{.scale = scale} * math::Transform3D{.rotation = rotation}).rotation;
}

void NodeTree3D::beginStep() {
    steps.begin([this](std::uint32_t index) { return getPlacement(index); }, [this](std::uint32_t index) { markChanged(index); });
}

void NodeTree3D::blendSteps(float share) {
    steps.blend(share, [this](std::uint32_t index) { return getPlacement(index); }, [this](std::uint32_t index) { markChanged(index); });
}

math::Transform3D NodeTree3D::getPlacement(std::uint32_t index) const noexcept {
    const Slot& slot = slots[index];
    return {.position = slot.position, .rotation = slot.rotation, .scale = slot.scale};
}

math::Transform3D NodeTree3D::getShownPlacement(std::uint32_t index) const noexcept {
    const math::Transform3D local = getPlacement(index);
    return slots[index].interpolate ? steps.getShown(index, local) : local;
}

void NodeTree3D::setInterpolating(std::uint32_t index, bool value) {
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

void NodeTree3D::writeTransforms(std::span<const Node3D> nodes, std::span<const float> values) {
    checkThread();
    if (values.size() < nodes.size() * kTransformFloats) {
        throw std::invalid_argument("The transforms of 3D nodes take seven floats for each node.");
    }

    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const Subject subject{.node = static_cast<std::int32_t>(check(nodes[place]))};
        const std::span<const float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        requireFinite(subject, "position", math::Vec3{node[0], node[1], node[2]});
        requireRotation(subject, "rotation", {node[3], node[4], node[5], node[6]});
    }

    for (std::size_t place = 0; place < nodes.size(); ++place) {
        const std::uint32_t index = nodes[place].getIndex();
        const std::span<const float> node = values.subspan(place * kTransformFloats, kTransformFloats);
        Slot& slot = slots[index];
        slot.position = {node[0], node[1], node[2]};
        slot.rotation = math::Quat{node[3], node[4], node[5], node[6]}.getNormalized();
        markPlaced({.slot = index, .position = true, .rotation = true});
    }
}

void NodeTree3D::readWorldTransforms(std::span<const Node3D> nodes, std::span<float> values) {
    if (values.size() < nodes.size() * kTransformFloats) {
        throw std::invalid_argument("The transforms of 3D nodes take seven floats for each node.");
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

// The positions move in 64 bits, so each one rounds once, to the float nearest to where it now lies. A node under a parent moves with it, unless it takes no position from the parent, whose own position is a place of the tree too.
void NodeTree3D::shiftOrigin(math::DVec3 offset) {
    checkThread();
    if (!offset.isFinite()) {
        throw std::invalid_argument("The offset of the origin of a 3D node tree must be a vector of three finite numbers.");
    }

    if (!originHold.empty()) {
        throw std::logic_error("The origin of a 3D node tree cannot move while " + std::string(originHold) + ". Move it from the update of a scene, a timer or a fixed step.");
    }

    if (offset.isZero()) {
        return;
    }

    for (std::uint32_t index = 0; index < slots.size(); ++index) {
        if (isAlive(index) && isPlaced(index)) {
            requireFinite({.node = static_cast<std::int32_t>(index)}, "position", offset.rebase(slots[index].position));
        }
    }

    originShifting.emit();
    origin += offset;
    for (std::uint32_t index = 0; index < slots.size(); ++index) {
        if (isAlive(index) && isPlaced(index)) {
            movePlaced(index, offset);
        }
    }

    announceOrigin({.origin = origin, .offset = offset, .restored = false});
}

void NodeTree3D::movePlaced(std::uint32_t index, const math::DVec3& offset) {
    slots[index].position = offset.rebase(slots[index].position);
    steps.movePositions(index, [&offset](math::Vec3 position) { return offset.rebase(position); });
    markChanged(index);
}

void NodeTree3D::moveFromOrigin(std::uint32_t index, const math::DVec3& asked) {
    if (asked != origin && isPlaced(index)) {
        movePlaced(index, origin - asked);
    }
}

void NodeTree3D::announceOrigin(const OriginShift3D& shift) {
    const HeldOrigin held(*this, "it tells its listeners of a move");
    originShifted.emitToAll(shift);
}

void NodeTree3D::followOrigin(const Node3D& node, const OriginFollow3D& options) {
    checkThread();
    static_cast<void>(check(node));
    if (!(options.step > 0.0F) || !std::isfinite(options.step)) {
        throw std::invalid_argument("The step by which the origin of a 3D node tree moves must be a finite number above zero.");
    }

    if (!(options.distance >= options.step) || !std::isfinite(options.distance)) {
        throw std::invalid_argument("The distance at which the origin of a 3D node tree follows a node must be a finite number of at least one step.");
    }

    followed = node.getKey();
    follow = options;
}

void NodeTree3D::stopFollowingOrigin() noexcept {
    followed = 0;
    follow = {};
}

// A node past the distance of at least one step is more than half a step away on one axis, so the origin always moves.
void NodeTree3D::followNode() {
    const Node3D node = getFollowedNode();
    if (!node.isValid()) {
        return;
    }

    const math::DVec3 position = math::DVec3::fromVec3(node.getWorldPosition());
    if (!position.isFinite() || position.getLength() <= static_cast<double>(follow.distance)) {
        return;
    }

    const auto step = static_cast<double>(follow.step);
    shiftOrigin({std::round(position.x / step) * step, std::round(position.y / step) * step, std::round(position.z / step) * step});
}

void NodeTree3D::saveTree(State& state) const {
    state.space = {.origin = origin, .followed = followed, .distance = follow.distance, .step = follow.step};
}

// The nodes took the positions of the state already, which stand around the origin of the state.
void NodeTree3D::restoreTree(const State& state) {
    followed = state.space.followed;
    follow = {.distance = state.space.distance, .step = state.space.step};
    const math::DVec3 offset = state.space.origin - origin;
    if (offset.isZero()) {
        return;
    }

    origin = state.space.origin;
    announceOrigin({.origin = origin, .offset = offset, .restored = true});
}

// A tree that never moved its origin hashes as its nodes alone.
void NodeTree3D::mixTree(core::Fnv1a<std::uint64_t>& hash) const noexcept {
    if (origin.isZero()) {
        return;
    }

    hash.mix(std::bit_cast<std::uint64_t>(origin.x));
    hash.mix(std::bit_cast<std::uint64_t>(origin.y));
    hash.mix(std::bit_cast<std::uint64_t>(origin.z));
}

void NodeTree3D::saveLocal(std::uint32_t index, std::span<std::uint32_t> words) const noexcept {
    const Slot& slot = slots[index];
    words[0] = std::bit_cast<std::uint32_t>(slot.position.x);
    words[1] = std::bit_cast<std::uint32_t>(slot.position.y);
    words[2] = std::bit_cast<std::uint32_t>(slot.position.z);
    words[3] = std::bit_cast<std::uint32_t>(slot.rotation.x);
    words[4] = std::bit_cast<std::uint32_t>(slot.rotation.y);
    words[5] = std::bit_cast<std::uint32_t>(slot.rotation.z);
    words[6] = std::bit_cast<std::uint32_t>(slot.rotation.w);
    words[7] = std::bit_cast<std::uint32_t>(slot.scale.x);
    words[8] = std::bit_cast<std::uint32_t>(slot.scale.y);
    words[9] = std::bit_cast<std::uint32_t>(slot.scale.z);
    words[10] = slot.layers;
    words[11] = std::bit_cast<std::uint32_t>(slot.renderOrder);

    std::uint32_t flags = 0;
    flags |= slot.visible ? kVisibleFlag : 0U;
    flags |= slot.isStatic ? kStaticFlag : 0U;
    flags |= slot.frustumCulling ? kFrustumCullingFlag : 0U;
    flags |= slot.inheritance.position ? kInheritPositionFlag : 0U;
    flags |= slot.inheritance.rotation ? kInheritRotationFlag : 0U;
    flags |= slot.inheritance.scale ? kInheritScaleFlag : 0U;
    flags |= slot.interpolate ? kInterpolateFlag : 0U;
    words[12] = flags;
}

bool NodeTree3D::restoreLocal(std::uint32_t index, std::span<const std::uint32_t> words) {
    std::array<std::uint32_t, kLocalWords> current{};
    saveLocal(index, current);
    if (std::ranges::equal(current, words)) {
        return false;
    }

    Slot& slot = slots[index];
    slot.position = {std::bit_cast<float>(words[0]), std::bit_cast<float>(words[1]), std::bit_cast<float>(words[2])};
    slot.rotation = math::Quat{std::bit_cast<float>(words[3]), std::bit_cast<float>(words[4]), std::bit_cast<float>(words[5]), std::bit_cast<float>(words[6])};
    slot.scale = {std::bit_cast<float>(words[7]), std::bit_cast<float>(words[8]), std::bit_cast<float>(words[9])};
    slot.layers = words[10];
    slot.renderOrder = std::bit_cast<int>(words[11]);

    const std::uint32_t flags = words[12];
    slot.visible = (flags & kVisibleFlag) != 0;
    slot.isStatic = (flags & kStaticFlag) != 0;
    slot.frustumCulling = (flags & kFrustumCullingFlag) != 0;
    slot.inheritance = {.position = (flags & kInheritPositionFlag) != 0, .rotation = (flags & kInheritRotationFlag) != 0, .scale = (flags & kInheritScaleFlag) != 0};
    setInterpolating(index, (flags & kInterpolateFlag) != 0);
    return true;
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
    setInterpolating(copy, from.interpolate);
    to.isStatic = from.isStatic;
    to.frustumCulling = from.frustumCulling;
}

// A node that keeps its place in the world reads its world state and the state of the new parent before it moves, and throws then when the parent cannot hold that place.
void NodeTree3D::moveSlot(std::uint32_t index, std::int32_t parent, bool keepWorld) {
    if (keepWorld) {
        refreshNode(index);
        if (parent != kNone) {
            refreshNode(static_cast<std::uint32_t>(parent));
        }
    }

    const Slot& moving = slots[index];
    const math::Vec3 worldPosition = moving.world.getTranslation();
    const math::Quat worldRotation = moving.worldRotation;
    const math::Vec3 worldScale = moving.worldScale;
    if (keepWorld && parent != kNone) {
        const Slot& holder = slots[static_cast<std::size_t>(parent)];
        const bool keepsPosition = !moving.inheritance.position || (holder.world.isInvertible() && holder.world.getAffineInverse().apply(worldPosition).isFinite());
        const bool keepsScale = !moving.inheritance.scale || (worldScale / holder.worldScale).isFinite();
        if (!keepsPosition || !keepsScale) {
            throw std::invalid_argument("A node cannot keep its place in the world under a parent scaled to nothing.");
        }
    }

    relink(index, parent);
    steps.settle(index);
    if (keepWorld) {
        setWorldPosition(index, worldPosition);
        setWorldScale(index, worldScale);
        setWorldRotation(index, worldRotation);
    }
}

Node3D NodeTree3D::nodeAt(std::int32_t index) const {
    return Node3D{handle(index)};
}

// The setters of world parts expect the parent to be up to date, and a part that the node does not inherit is its world part already.
void NodeTree3D::setWorldPosition(std::uint32_t index, math::Vec3 value) {
    const Subject subject{.node = static_cast<std::int32_t>(index)};
    requireFinite(subject, "worldPosition", value);
    Slot& slot = slots[index];
    const std::int32_t parent = parents[index];
    if (parent == kNone || !slot.inheritance.position) {
        slot.position = value;
        markPlaced({.slot = index, .position = true});
        return;
    }

    const math::Mat4& parentWorld = slots[static_cast<std::size_t>(parent)].world;
    if (!parentWorld.isInvertible()) {
        throw std::invalid_argument("A node under a parent scaled to nothing has no local position for a world position.");
    }

    const math::Vec3 position = parentWorld.getAffineInverse().apply(value);
    requireFinite(subject, "position", position);
    slot.position = position;
    markPlaced({.slot = index, .position = true});
}

// The world rotation holds the half turn that the mirrors of the node itself fold into, which leaves it again here, so the node keeps its own scale.
void NodeTree3D::setWorldRotation(std::uint32_t index, math::Quat value) {
    requireRotation({.node = static_cast<std::int32_t>(index)}, "worldRotation", value);
    Slot& slot = slots[index];
    math::Quat rotation = value.getNormalized();
    if (std::signbit(slot.scale.y) || std::signbit(slot.scale.z)) {
        rotation = rotation * math::Transform3D{.scale = slot.scale}.foldMirrors().rotation.getInverse();
    }

    const std::int32_t parent = parents[index];
    if (parent == kNone || !slot.inheritance.rotation) {
        slot.rotation = rotation;
        markPlaced({.slot = index, .rotation = true});
        return;
    }

    slot.rotation = mirrorUnder(index, slots[static_cast<std::size_t>(parent)].worldRotation.getInverse() * rotation).getNormalized();
    markPlaced({.slot = index, .rotation = true});
}

// The world scale holds its mirror on x alone, so the node keeps the mirrors of its own y and z, and x takes the one that is left.
void NodeTree3D::setWorldScale(std::uint32_t index, math::Vec3 value) {
    Slot& slot = slots[index];
    const std::int32_t parent = parents[index];
    const math::Vec3 scale = parent == kNone || !slot.inheritance.scale ? value : value / slots[static_cast<std::size_t>(parent)].worldScale;
    const bool turns = std::signbit(slot.scale.y) == std::signbit(slot.scale.z);
    slot.scale = {turns ? scale.x : -scale.x, std::copysign(scale.y, slot.scale.y), std::copysign(scale.z, slot.scale.z)};
    markChanged(index);
}

NodeProperties3D NodeTree3D::readProperties(const core::Json& description, std::string_view path) {
    using nodes::DescriptionReader;
    const NodeProperties3D defaults;
    return {
        .position = DescriptionReader::vec3(description, "position", defaults.position, path),
        .rotation = DescriptionReader::quat(description, "rotation", defaults.rotation, path),
        .scale = DescriptionReader::vec3(description, "scale", defaults.scale, path),
        .visible = DescriptionReader::flag(description, "visible", defaults.visible, path),
        .layers = DescriptionReader::mask(description, "layers", defaults.layers, path),
        .isStatic = DescriptionReader::flag(description, "static", defaults.isStatic, path),
        .frustumCulling = DescriptionReader::flag(description, "frustumCulling", defaults.frustumCulling, path),
        .renderOrder = DescriptionReader::integer(description, "renderOrder", defaults.renderOrder, path),
        .inheritance =
            {
                .position = DescriptionReader::flag(description, "inheritPosition", defaults.inheritance.position, path),
                .rotation = DescriptionReader::flag(description, "inheritRotation", defaults.inheritance.rotation, path),
                .scale = DescriptionReader::flag(description, "inheritScale", defaults.inheritance.scale, path),
            },
        .interpolate = DescriptionReader::flag(description, "interpolate", defaults.interpolate, path),
    };
}

void NodeTree3D::checkLocal(const core::Json& description, std::string_view path) const {
    static_cast<void>(readProperties(description, path));
}

void NodeTree3D::readLocal(std::uint32_t index, const core::Json& description) {
    setLocal(index, readProperties(description, {}));
}

void NodeTree3D::writeLocal(std::uint32_t index, core::Json& description, const core::Json& base) const {
    const Slot& slot = slots[index];
    const NodeProperties3D before = readProperties(base, {});
    if (slot.position != before.position) {
        description["position"] = {core::JsonNumber::fromFloat(slot.position.x), core::JsonNumber::fromFloat(slot.position.y), core::JsonNumber::fromFloat(slot.position.z)};
    }

    if (slot.rotation != before.rotation) {
        description["rotation"] = {core::JsonNumber::fromFloat(slot.rotation.x), core::JsonNumber::fromFloat(slot.rotation.y), core::JsonNumber::fromFloat(slot.rotation.z), core::JsonNumber::fromFloat(slot.rotation.w)};
    }

    if (slot.scale != before.scale) {
        description["scale"] = {core::JsonNumber::fromFloat(slot.scale.x), core::JsonNumber::fromFloat(slot.scale.y), core::JsonNumber::fromFloat(slot.scale.z)};
    }

    // clang-format off
    const auto put = [&description](std::string_view field, auto value, auto held) {
        if (value != held) {
            description[std::string(field)] = value;
        }
    };
    // clang-format on
    put("visible", slot.visible, before.visible);
    put("layers", slot.layers, before.layers);
    put("static", slot.isStatic, before.isStatic);
    put("frustumCulling", slot.frustumCulling, before.frustumCulling);
    put("renderOrder", slot.renderOrder, before.renderOrder);
    put("inheritPosition", slot.inheritance.position, before.inheritance.position);
    put("inheritRotation", slot.inheritance.rotation, before.inheritance.rotation);
    put("inheritScale", slot.inheritance.scale, before.inheritance.scale);
    put("interpolate", slot.interpolate, before.interpolate);
}

} // namespace haylen::nodes3d
