#include "3d/graphics/MeshComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics3d {

MeshComponent3D::MeshComponent3D(core::TypeRegistry& types, std::shared_ptr<const LodGroupComponent3D> groupType, std::shared_ptr<const ClipGroupComponent3D> clipType, std::shared_ptr<const nodes::ComponentType> animatorType) : ComponentType(types.add<Settings>()), lodGroups(std::move(groupType)), clipGroups(std::move(clipType)), animators(std::move(animatorType)), attachments(std::make_shared<Attachments>()) {}

void MeshComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("MeshComponent3D");
    type.defaults();
    type.field<&Settings::tint>("tint", {.flags = {.serialize = true, .animate = true, .inspect = true}});
    type.field<&Settings::customData>("customData", {.flags = {.serialize = true, .animate = true, .inspect = true}});
    type.field<&Settings::lightMapPlace>("lightMapPlace", {.flags = {.serialize = true, .animate = true, .inspect = true}});
    type.field<&Settings::layers>("layers", {.flags = saved});
    type.field<&Settings::castsShadows>("castsShadows", {.flags = saved});
    type.field<&Settings::receivesShadows>("receivesShadows", {.flags = saved});
    type.field<&Settings::shadowOnly>("shadowOnly", {.flags = saved});
    type.field<&Settings::visible>("visible", {.flags = saved});
    type.field<&Settings::lodBias>("lodBias", {.flags = saved});
    type.field<&Settings::lodGroupLevel>("lodGroupLevel", {.flags = saved});
    type.field<&Settings::dualQuaternions>("dualQuaternions", {.flags = saved});
}

std::shared_ptr<RenderWorld3D> MeshComponent3D::Attachments::find(const nodes3d::NodeTree3D& tree) const {
    for (const Link& link : links) {
        if (link.tree.lock().get() == &tree) {
            return link.world.lock();
        }
    }

    return nullptr;
}

// A tree keeps one world, so a link whose tree or world went is dropped as the next attachment looks through them.
void MeshComponent3D::attach(const std::shared_ptr<nodes3d::NodeTree3D>& tree, const std::shared_ptr<RenderWorld3D>& world) {
    std::erase_if(attachments->links, [&tree](const Attachments::Link& link) { return link.tree.expired() || link.world.expired() || link.tree.lock() == tree; });
    attachments->links.push_back({.tree = tree, .world = world});
}

std::shared_ptr<RenderWorld3D> MeshComponent3D::find(const nodes3d::NodeTree3D& tree) const {
    return attachments->find(tree);
}

// The clip groups come first, since the meshes join them.
void MeshComponent3D::sync() {
    for (ClipGroupComponent3D::Pool* groups : clipGroups->getPools()) {
        groups->sync(attachments->find(groups->getTree()));
    }

    for (Pool* pool : attachments->pools) {
        pool->sync();
    }
}

ClipGroup3D MeshComponent3D::findClipGroup(const nodes3d::Node3D& node) const {
    ClipGroupComponent3D::Pool* groups = clipGroups->find(node.getTree());
    if (groups == nullptr) {
        return {};
    }

    groups->prepare(attachments->find(node.getTree()));
    return groups->find(node);
}

std::optional<nodes3d::Node3D> MeshComponent3D::findNode(const RenderWorld3D& world, MeshInstance3D instance) const {
    for (const Pool* pool : attachments->pools) {
        if (std::optional<nodes3d::Node3D> node = pool->findNode(world, instance)) {
            return node;
        }
    }

    const std::shared_ptr<RenderWorld3D::Part> part = world.findPart(instance);
    const auto found = attachments->parts.find(part.get());
    return found != attachments->parts.end() ? std::optional(found->second) : std::nullopt;
}

void MeshComponent3D::keepPart(const RenderWorld3D::Part& part, const nodes3d::Node3D& node) const {
    attachments->parts.insert_or_assign(&part, node);
}

void MeshComponent3D::forgetPart(const RenderWorld3D::Part& part) const noexcept {
    attachments->parts.erase(&part);
}

// The world matrix of a node is the matrix of its space times its own, whatever it inherits, so the space is the world matrix without its own, which a scale of zero leaves without an inverse.
bool MeshComponent3D::place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const {
    const std::optional<nodes3d::Node3D> node = findNode(world, instance);
    if (!node) {
        return false;
    }

    const math::Mat4 own = node->getTransform().toMatrix();
    if (!own.isInvertible()) {
        return false;
    }

    placement.transform = own;
    placement.parent = node->getWorldMatrix() * own.getAffineInverse();
    return true;
}

void MeshComponent3D::move(RenderWorld3D& world, MeshInstance3D instance, const math::Mat4& transform) const {
    std::optional<nodes3d::Node3D> node = findNode(world, instance);
    if (node) {
        node->setTransform(math::Transform3D::fromMatrix(transform));
    }
}

std::vector<nodes::ComponentStore::Place> MeshComponent3D::collect(const nodes3d::Node3D& root) const {
    std::vector<nodes::ComponentStore::Place> places;
    nodes::ComponentStore& components = root.getTree().getComponents();
    std::vector<nodes3d::Node3D> found{root};
    for (std::size_t index = 0; index < found.size(); ++index) {
        const nodes3d::Node3D node = found[index];
        std::ranges::copy(node.getChildren(), std::back_inserter(found));
        if (components.has(node, *this)) {
            places.push_back(components.locate(node, *this));
        }
    }

    return places;
}

std::optional<math::Box3D> MeshComponent3D::measure(const nodes3d::Node3D& root) const {
    std::optional<math::Box3D> box;
    for (const nodes::ComponentStore::Place& place : collect(root)) {
        const Pool& pool = static_cast<const Pool&>(place.pool);
        if (const std::optional<math::Box3D> part = pool.measure(pool.at(place.index))) {
            box = box ? box->merged(*part) : *part;
        }
    }

    return box;
}

void MeshComponent3D::setOutline(const nodes3d::Node3D& root, const std::optional<RenderWorld3D::Outline>& outline) const {
    RenderWorld3D::checkOutline(outline);
    for (const nodes::ComponentStore::Place& place : collect(root)) {
        static_cast<Pool&>(place.pool).setOutline(place.index, outline);
    }
}

std::optional<RenderWorld3D::Outline> MeshComponent3D::getOutline(const nodes3d::Node3D& root) const {
    for (const nodes::ComponentStore::Place& place : collect(root)) {
        if (const Entry& entry = static_cast<const Pool&>(place.pool).at(place.index); entry.outline) {
            return entry.outline;
        }
    }

    return std::nullopt;
}

void MeshComponent3D::drawSkeletons(DebugDraw3D& draw, math::Color color) const {
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (!world) {
        return;
    }

    for (const Pool* pool : attachments->pools) {
        pool->drawSkeletons(draw, *world, color);
    }
}

const MeshComponent3D::Entry& MeshComponent3D::getEntry(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<const Pool&>(place.pool).at(place.index);
}

void MeshComponent3D::setMesh(const nodes::Component& component, Mesh3D mesh, std::vector<Material3D> materials) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setMesh(place.index, std::move(mesh), std::move(materials));
}

void MeshComponent3D::setSplats(const nodes::Component& component, Splats3D splats) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setSplats(place.index, std::move(splats));
}

const std::optional<Splats3D>& MeshComponent3D::getSplats(const nodes::Component& component) {
    return getEntry(component).splats;
}

void MeshComponent3D::setSkin(const nodes::Component& component, std::shared_ptr<const animation3d::Skin3D> skin) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setSkin(place.index, std::move(skin));
}

void MeshComponent3D::setMorphWeights(const nodes::Component& component, std::span<const float> weights) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setMorphWeights(place.index, weights);
}

void MeshComponent3D::setAttributes(const nodes::Component& component, std::vector<math::Vec4> attributes) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setAttributes(place.index, std::move(attributes));
}

std::span<const math::Vec4> MeshComponent3D::getAttributes(const nodes::Component& component) {
    return getEntry(component).attributes;
}

void MeshComponent3D::setCopies(const nodes::Component& component, std::optional<Copies3D> copies) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setCopies(place.index, std::move(copies));
}

const std::optional<Copies3D>& MeshComponent3D::getCopies(const nodes::Component& component) {
    return getEntry(component).copies;
}

std::span<const float> MeshComponent3D::getMorphWeights(const nodes::Component& component) {
    return getEntry(component).weights;
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> MeshComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

// The pool follows the nodes that move from the moment it exists, which is for as long as its tree lives.
MeshComponent3D::Pool::Pool(const MeshComponent3D& meshType, nodes3d::NodeTree3D& owner) : ComponentPool(meshType), animators(meshType.animators), lodGroups(meshType.lodGroups), clipGroups(meshType.clipGroups), attachments(meshType.attachments), tree(owner) {
    attachments->pools.push_back(this);
    tree.setTrackingMoves(true);
}

MeshComponent3D::Pool::~Pool() {
    std::erase(attachments->pools, this);
    for (Entry& entry : entries) {
        release(entry);
    }
}

void MeshComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
    bySlot[node.getIndex()] = entries.size() - 1;
}

// The last entry moves into the place that frees, so every list that names it by its place follows it there.
void MeshComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    bySlot.erase(entries[index].node.getIndex());
    std::erase(pending, index);
    std::erase(skinned, index);
    std::erase(morphed, index);
    const std::size_t last = entries.size() - 1;
    if (index != last) {
        entries[index] = std::move(entries[last]);
        std::ranges::replace(pending, last, index);
        std::ranges::replace(skinned, last, index);
        std::ranges::replace(morphed, last, index);
        bySlot[entries[index].node.getIndex()] = index;
    }

    entries.pop_back();
}

// A mesh that does not show yet refuses its settings here too, so no frame fails later on a value that the component kept.
void MeshComponent3D::Pool::apply(std::size_t index) {
    const Entry& entry = entries[index];
    RenderWorld3D::checkLodBias(entry.settings.lodBias);
    Copies3D::checkLightMapPlace(entry.settings.lightMapPlace);
    if (entry.instance && attached) {
        show(entry);
    }
}

// A clone shows the mesh, the materials, the skin, the morph weights, the attributes, the outline and the copies of its source too, which are no properties of the component, and its skin follows the animator above the clone.
void MeshComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    Mesh3D mesh = entries[index].mesh;
    std::vector<Material3D> materials = entries[index].materials;
    std::shared_ptr<const animation3d::Skin3D> skin = entries[index].skin;
    std::vector<float> weights = entries[index].weights;
    std::vector<math::Vec4> attributes = entries[index].attributes;
    const std::optional<RenderWorld3D::Outline> outline = entries[index].outline;
    std::optional<Copies3D> copies = entries[index].copies;
    std::optional<Splats3D> splats = entries[index].splats;
    ComponentPool::copy(index, node);
    const std::size_t made = entries.size() - 1;
    entries[made].mesh = std::move(mesh);
    entries[made].materials = std::move(materials);
    entries[made].weights = std::move(weights);
    entries[made].attributes = std::move(attributes);
    entries[made].outline = outline;
    entries[made].copies = std::move(copies);
    entries[made].splats = std::move(splats);
    if (skin) {
        setSkin(made, std::move(skin));
    }

    if (entries[made].mesh.isValid()) {
        followMorphs(made);
        wait(made);
    }
}

void MeshComponent3D::Pool::run(nodes::Phase, const Batch&) {}

void MeshComponent3D::Pool::setMesh(std::size_t index, Mesh3D mesh, std::vector<Material3D> materials) {
    if (!mesh.isValid()) {
        throw std::invalid_argument("A mesh component needs a valid mesh.");
    }

    if (materials.empty() || !std::ranges::all_of(materials, [](const Material3D& material) { return material.isValid(); })) {
        throw std::invalid_argument("A mesh component needs at least one material, and every material must be valid.");
    }

    Entry& entry = entries[index];
    release(entry);
    entry.mesh = std::move(mesh);
    entry.materials = std::move(materials);
    entry.splats.reset();
    keepFittingWeights(entry);
    followMorphs(index);
    wait(index);
}

void MeshComponent3D::Pool::setSplats(std::size_t index, Splats3D splats) {
    if (!splats.isValid()) {
        throw std::invalid_argument("A mesh component that draws a cloud of splats needs a valid cloud.");
    }

    Entry& entry = entries[index];
    if (entry.copies) {
        throw std::invalid_argument("A mesh component with copies draws no cloud of splats. Draw each cloud with a component of its own.");
    }

    release(entry);
    entry.mesh = splats.getMesh();
    entry.materials = {splats.getMaterial()};
    entry.splats = std::move(splats);
    entry.outline.reset();
    keepFittingWeights(entry);
    followMorphs(index);
    wait(index);
}

void MeshComponent3D::Pool::keepFittingWeights(Entry& entry) {
    if (entry.weights.size() != entry.mesh.getMorphReaches().size()) {
        entry.weights.clear();
    }
}

// A mesh with morph targets follows the tracks of weights of the animator above it, which only the plugin of 3D animation brings.
void MeshComponent3D::Pool::followMorphs(std::size_t index) {
    std::erase(morphed, index);
    if (animators && entries[index].mesh.hasMorphTargets()) {
        morphed.push_back(index);
    }
}

void MeshComponent3D::Pool::setSkin(std::size_t index, std::shared_ptr<const animation3d::Skin3D> skin) {
    if (skin && !animators) {
        throw std::logic_error("A skinned mesh takes its pose from an animator, which the plugin \"haylen.animation3d\" holds. Keep that plugin in the \"engine\" section of \"haylen.json\".");
    }

    std::erase(skinned, index);
    if (skin) {
        skinned.push_back(index);
    }

    entries[index].skin = std::move(skin);
}

void MeshComponent3D::Pool::setMorphWeights(std::size_t index, std::span<const float> weights) {
    Entry& entry = entries[index];
    if (!weights.empty()) {
        checkMorphWeights(entry.mesh, weights);
    }

    // The weights may be those that the entry holds, which `getMorphWeights` returned.
    if (weights.data() != entry.weights.data()) {
        entry.weights.assign(weights.begin(), weights.end());
    }

    if (entry.instance && attached && !entry.weights.empty()) {
        attached->setMorphWeights(*entry.instance, entry.weights);
    }
}

void MeshComponent3D::Pool::setAttributes(std::size_t index, std::vector<math::Vec4> attributes) {
    Copies3D::checkAttributes(attributes);
    Entry& entry = entries[index];
    entry.attributes = std::move(attributes);
    if (entry.instance && attached) {
        attached->setAttributes(*entry.instance, entry.attributes);
    }
}

void MeshComponent3D::Pool::setOutline(std::size_t index, const std::optional<RenderWorld3D::Outline>& outline) {
    Entry& entry = entries[index];
    if (entry.splats) {
        return;
    }

    entry.outline = outline;
    if (entry.instance && attached) {
        attached->setOutline(*entry.instance, outline);
    }
}

void MeshComponent3D::Pool::setCopies(std::size_t index, std::optional<Copies3D> copies) {
    if (copies) {
        copies->check();
    }

    Entry& entry = entries[index];
    if (copies && entry.splats) {
        throw std::invalid_argument("A mesh component that draws a cloud of splats takes no copies. Draw each cloud with a component of its own.");
    }
    entry.copies = std::move(copies);
    if (entry.instance && attached) {
        batch(entry);
    }
}

void MeshComponent3D::Pool::checkMorphWeights(const Mesh3D& mesh, std::span<const float> weights) {
    const std::size_t targets = mesh.getMorphReaches().size();
    if (targets == 0) {
        throw std::invalid_argument("The mesh of the component has no morph targets, so it takes no morph weights.");
    }

    if (weights.size() != targets) {
        throw std::invalid_argument(std::format("The mesh of the component takes one morph weight for each of its {} targets, while {} were given.", targets, weights.size()));
    }

    if (!std::ranges::all_of(weights, [](float weight) { return std::isfinite(weight); })) {
        throw std::invalid_argument("The morph weights of a mesh component must be finite numbers.");
    }
}

// A tree that changes its world lets go of every instance first, and every mesh waits to show in the new world. The tree brings its world state up to date first, so the nodes that moved since the last read are among the moves.
void MeshComponent3D::Pool::sync() {
    const std::shared_ptr<RenderWorld3D> world = attachments->find(tree);
    if (world != attached) {
        releaseAll();
        attached = world;
    }

    tree.update();
    moved.clear();
    tree.takeMoved(moved);
    LodGroupComponent3D::Pool* groups = lodGroups->find(tree);
    const bool relevelled = groups != nullptr && groups->sync(world, moved);
    const ClipGroupComponent3D::Pool* clips = clipGroups->find(tree);
    const std::uint64_t builds = clips != nullptr ? clips->getBuildCount() : 0;
    const bool regrouped = relevelled || builds != clipBuilds;
    clipBuilds = builds;
    if (!world) {
        return;
    }

    for (const std::size_t index : pending) {
        entries[index].pending = false;
        build(entries[index]);
    }

    pending.clear();
    if (regrouped) {
        for (const Entry& entry : entries) {
            join(entry);
        }
    }

    for (const std::uint32_t slot : moved) {
        const auto found = bySlot.find(slot);
        if (found == bySlot.end()) {
            continue;
        }

        const Entry& entry = entries[found->second];
        if (entry.instance && entry.node.isValid()) {
            attached->setTransform(*entry.instance, entry.node.getWorldMatrix());
            attached->setVisible(*entry.instance, entry.settings.visible && entry.node.isWorldVisible());
            join(entry);
        }
    }

    for (const std::size_t index : skinned) {
        pose(entries[index]);
    }

    for (const std::size_t index : morphed) {
        morph(entries[index]);
    }
}

// A skinned mesh shows the rest of its vertices until an animator of the skeleton of its skin holds a pose, and a mesh without joints that takes the place of a skinned one bends by none.
void MeshComponent3D::Pool::pose(const Entry& entry) {
    if (!entry.instance || !entry.node.isValid()) {
        return;
    }

    if (const animation3d::Pose3D* current = findPose(entry)) {
        attached->setPose(*entry.instance, *entry.skin, *current);
    }
}

const animation3d::Pose3D* MeshComponent3D::Pool::findPose(const Entry& entry) const {
    if (!entry.mesh.isSkinned()) {
        return nullptr;
    }

    const std::optional<animation3d::Animator3D> animator = findAnimator(entry.node);
    const animation3d::Pose3D* current = animator ? animator->getPose() : nullptr;
    return current != nullptr && current->getSkeletonPointer() == entry.skin->getSkeletonPointer() ? current : nullptr;
}

std::optional<math::Box3D> MeshComponent3D::Pool::measure(const Entry& entry) const {
    if (entry.splats || entry.copies || (entry.mesh.isValid() && (entry.mesh.isSkinned() || entry.mesh.hasMorphTargets()))) {
        return entry.instance ? std::optional(attached->getBounds(*entry.instance).getBounds()) : std::nullopt;
    }

    return entry.mesh.isValid() ? std::optional(entry.mesh.getBox().transformed(entry.node.getWorldMatrix())) : std::nullopt;
}

// The skins of one model, such as a body and its clothes, bend by one pose and join the pool in a row, so a pose equal to the one before draws no second time.
void MeshComponent3D::Pool::drawSkeletons(DebugDraw3D& draw, const RenderWorld3D& world, math::Color color) const {
    if (attached.get() != &world) {
        return;
    }

    const animation3d::Pose3D* last = nullptr;
    for (const std::size_t index : skinned) {
        const Entry& entry = entries[index];
        const animation3d::Pose3D* current = entry.instance && entry.node.isValid() ? findPose(entry) : nullptr;
        if (current != nullptr && current != last && world.isVisible(*entry.instance)) {
            DebugShapes3D::drawSkeleton(draw, *current, world.getTransform(*entry.instance), color, {.depthTest = false});
            last = current;
        }
    }
}

// A mesh keeps the weights it holds while no track of weights of the animator above it keys its node.
void MeshComponent3D::Pool::morph(const Entry& entry) {
    if (!entry.instance || !entry.node.isValid()) {
        return;
    }

    const std::optional<animation3d::Animator3D> animator = findAnimator(entry.node);
    if (!animator) {
        return;
    }

    const std::span<const float> weights = animator->getMorphWeights(entry.node);
    if (!weights.empty()) {
        attached->setMorphWeights(*entry.instance, weights);
    }
}

std::optional<animation3d::Animator3D> MeshComponent3D::Pool::findAnimator(const nodes3d::Node3D& node) const {
    nodes3d::Node3D holder = node;
    while (holder.isValid() && !tree.getComponents().has(holder, *animators)) {
        holder = holder.getParent();
    }

    if (!holder.isValid()) {
        return std::nullopt;
    }

    return animation3d::Animator3D(nodes::Component(holder, animators));
}

void MeshComponent3D::Pool::releaseAll() {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        release(entries[index]);
        if (entries[index].mesh.isValid()) {
            wait(index);
        }
    }
}

void MeshComponent3D::Pool::release(Entry& entry) {
    if (entry.instance && attached) {
        nodeOfInstance.erase(entry.instance->slot);
        attached->remove(*entry.instance);
    }

    entry.instance.reset();
}

void MeshComponent3D::Pool::wait(std::size_t index) {
    if (!entries[index].pending) {
        entries[index].pending = true;
        pending.push_back(index);
    }
}

void MeshComponent3D::Pool::build(Entry& entry) {
    const Settings& settings = entry.settings;
    entry.instance = attached->add({.mesh = entry.mesh, .materials = entry.materials, .transform = entry.node.getWorldMatrix(), .tint = settings.tint, .customData = settings.customData, .attributes = entry.attributes, .lightMapPlace = settings.lightMapPlace, .layers = settings.layers, .castsShadows = settings.castsShadows, .receivesShadows = settings.receivesShadows, .shadowOnly = settings.shadowOnly, .visible = settings.visible && entry.node.isWorldVisible(), .lodBias = settings.lodBias, .outline = entry.outline, .dualQuaternions = settings.dualQuaternions});
    nodeOfInstance.insert_or_assign(entry.instance->slot, entry.node.getIndex());
    if (entry.splats) {
        attached->setSplats(*entry.instance, *entry.splats);
    }

    if (!entry.weights.empty()) {
        attached->setMorphWeights(*entry.instance, entry.weights);
    }

    if (entry.copies) {
        batch(entry);
    }

    join(entry);
}

void MeshComponent3D::Pool::join(const Entry& entry) {
    if (!entry.instance || !entry.node.isValid()) {
        return;
    }

    if (const LodGroupComponent3D::Pool* groups = lodGroups->find(tree)) {
        const LodGroup3D group = groups->find(entry.node);
        const LodGroups3D::Membership membership{.group = group, .level = group.isValid() ? entry.settings.lodGroupLevel : 0};
        if (attached->getMembership(*entry.instance) != membership) {
            attached->joinLodGroup(*entry.instance, membership);
        }
    }

    if (const ClipGroupComponent3D::Pool* clips = clipGroups->find(tree)) {
        const ClipGroup3D group = clips->find(entry.node);
        if (attached->getJoinedClipGroup(*entry.instance) != group) {
            attached->joinClipGroup(*entry.instance, group);
        }
    }
}

void MeshComponent3D::Pool::batch(const Entry& entry) {
    if (entry.copies) {
        attached->setBatch(*entry.instance, *entry.copies);
    } else {
        attached->clearBatch(*entry.instance);
    }
}

void MeshComponent3D::Pool::show(const Entry& entry) {
    const Settings& settings = entry.settings;
    attached->setTint(*entry.instance, settings.tint);
    attached->setCustomData(*entry.instance, settings.customData);
    attached->setLightMapPlace(*entry.instance, settings.lightMapPlace);
    attached->setLayers(*entry.instance, settings.layers);
    attached->setCastsShadows(*entry.instance, settings.castsShadows);
    attached->setReceivesShadows(*entry.instance, settings.receivesShadows);
    attached->setShadowOnly(*entry.instance, settings.shadowOnly);
    attached->setVisible(*entry.instance, settings.visible && entry.node.isWorldVisible());
    attached->setLodBias(*entry.instance, settings.lodBias);
    attached->setDualQuaternions(*entry.instance, settings.dualQuaternions);
    join(entry);
}

std::optional<nodes3d::Node3D> MeshComponent3D::Pool::findNode(const RenderWorld3D& world, MeshInstance3D instance) const {
    if (attached.get() != &world) {
        return std::nullopt;
    }

    const auto found = nodeOfInstance.find(instance.slot);
    if (found == nodeOfInstance.end()) {
        return std::nullopt;
    }

    const Entry& entry = entries[bySlot.at(found->second)];
    return entry.instance == instance ? std::optional(entry.node) : std::nullopt;
}

} // namespace haylen::graphics3d
