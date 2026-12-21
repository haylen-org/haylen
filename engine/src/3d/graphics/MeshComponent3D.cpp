#include "3d/graphics/MeshComponent3D.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::graphics3d {

MeshComponent3D::MeshComponent3D(core::TypeRegistry& types) : ComponentType(types.add<Settings>()), attachments(std::make_shared<Attachments>()) {}

void MeshComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("MeshComponent3D");
    type.field<&Settings::tint>("tint", {.flags = {.serialize = true, .animate = true, .inspect = true}});
    type.field<&Settings::layers>("layers", {.flags = saved});
    type.field<&Settings::castsShadows>("castsShadows", {.flags = saved});
    type.field<&Settings::visible>("visible", {.flags = saved});
    type.field<&Settings::lodBias>("lodBias", {.flags = saved});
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

void MeshComponent3D::detach(const nodes3d::NodeTree3D& tree) {
    std::erase_if(attachments->links, [&tree](const Attachments::Link& link) { return link.tree.lock().get() == &tree; });
}

std::shared_ptr<RenderWorld3D> MeshComponent3D::find(const nodes3d::NodeTree3D& tree) const {
    return attachments->find(tree);
}

void MeshComponent3D::sync() {
    for (Pool* pool : attachments->pools) {
        pool->sync();
    }
}

std::optional<nodes3d::Node3D> MeshComponent3D::findNode(const RenderWorld3D& world, MeshInstance3D instance) const {
    for (const Pool* pool : attachments->pools) {
        if (std::optional<nodes3d::Node3D> node = pool->findNode(world, instance)) {
            return node;
        }
    }

    return std::nullopt;
}

// The world matrix of a node is the matrix of its space times its own, whatever it inherits, so the space is the world matrix without its own, which a scale of zero leaves without an inverse.
bool MeshComponent3D::place(const RenderWorld3D& world, MeshInstance3D instance, debug::Picking::Placement3D& placement) const {
    const std::optional<nodes3d::Node3D> node = findNode(world, instance);
    if (!node) {
        return false;
    }

    const math::Transform3D local = node->getTransform();
    const math::Mat4 own = local.toMatrix();
    if (!own.isInvertible()) {
        return false;
    }

    placement.transform = local;
    placement.parent = node->getWorldMatrix() * own.getInverse();
    placement.form = debug::Picking::Placement3D::Form::Parts;
    return true;
}

void MeshComponent3D::setMesh(const nodes::Component& component, Mesh3D mesh, std::vector<Material3D> materials) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setMesh(place.index, std::move(mesh), std::move(materials));
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> MeshComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

// The pool follows the nodes that move from the moment it exists, which is for as long as its tree lives.
MeshComponent3D::Pool::Pool(const MeshComponent3D& meshType, nodes3d::NodeTree3D& owner) : ComponentPool(meshType), attachments(meshType.attachments), tree(owner) {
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
    const std::size_t last = entries.size() - 1;
    if (index != last) {
        entries[index] = std::move(entries[last]);
        std::ranges::replace(pending, last, index);
        bySlot[entries[index].node.getIndex()] = index;
    }

    entries.pop_back();
}

void MeshComponent3D::Pool::apply(std::size_t index) {
    const Entry& entry = entries[index];
    if (entry.instance && attached) {
        show(entry);
    }
}

// A clone shows the mesh and the materials of its source too, which are no properties of the component.
void MeshComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    Mesh3D mesh = entries[index].mesh;
    std::vector<Material3D> materials = entries[index].materials;
    ComponentPool::copy(index, node);
    const std::size_t made = entries.size() - 1;
    entries[made].mesh = std::move(mesh);
    entries[made].materials = std::move(materials);
    if (entries[made].mesh.isValid()) {
        wait(made);
    }
}

void MeshComponent3D::Pool::run(Phase, const Batch&) {}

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
    wait(index);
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
    if (!world) {
        return;
    }

    for (const std::size_t index : pending) {
        entries[index].pending = false;
        build(entries[index]);
    }

    pending.clear();
    for (const std::uint32_t slot : moved) {
        const auto found = bySlot.find(slot);
        if (found == bySlot.end()) {
            continue;
        }

        const Entry& entry = entries[found->second];
        if (entry.instance && entry.node.isValid()) {
            attached->setTransform(*entry.instance, entry.node.getWorldMatrix());
            attached->setVisible(*entry.instance, entry.settings.visible && entry.node.isWorldVisible());
        }
    }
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
    entry.instance = attached->add({.mesh = entry.mesh, .materials = entry.materials, .transform = entry.node.getWorldMatrix(), .tint = settings.tint, .layers = settings.layers, .castsShadows = settings.castsShadows, .visible = settings.visible && entry.node.isWorldVisible(), .lodBias = settings.lodBias});
}

void MeshComponent3D::Pool::show(const Entry& entry) {
    const Settings& settings = entry.settings;
    attached->setTint(*entry.instance, settings.tint);
    attached->setLayers(*entry.instance, settings.layers);
    attached->setCastsShadows(*entry.instance, settings.castsShadows);
    attached->setVisible(*entry.instance, settings.visible && entry.node.isWorldVisible());
    attached->setLodBias(*entry.instance, settings.lodBias);
}

std::optional<nodes3d::Node3D> MeshComponent3D::Pool::findNode(const RenderWorld3D& world, MeshInstance3D instance) const {
    if (attached.get() != &world) {
        return std::nullopt;
    }

    const auto found = std::ranges::find_if(entries, [instance](const Entry& entry) { return entry.instance == instance; });
    if (found == entries.end()) {
        return std::nullopt;
    }

    return found->node;
}

} // namespace haylen::graphics3d
