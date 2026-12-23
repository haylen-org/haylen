#include "3d/graphics/ModelCopies3D.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/LightProbeGridComponent3D.hpp"
#include "3d/graphics/LineComponent3D.hpp"
#include "3d/graphics/MeshComponent3D.hpp"
#include "3d/graphics/ModelMedia3D.hpp"
#include "3d/graphics/PointCloudComponent3D.hpp"
#include "3d/graphics/PointComponent3D.hpp"
#include "3d/graphics/ReflectionProbeComponent3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeEvent.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

std::size_t ModelCopies3D::requireScene(const Model3D& model, std::string_view name) {
    const std::optional<std::size_t> found = model.findScene(name);
    if (!found) {
        throw std::invalid_argument(std::format("The model \"{}\" has no scene \"{}\". Pick one of the names of its \"scenes\".", model.getFile(), name));
    }

    return *found;
}

// The listeners hear of the root once the copy stands whole and is followed, so one that takes the root away or adds to it finds a finished copy.
nodes3d::Node3D ModelCopies3D::instantiate(const Model3D& model, nodes3d::NodeTree3D& tree, const nodes3d::Node3D& parent, nodes3d::NodeProperties3D properties, std::optional<std::size_t> scene) {
    nodes::NodeTree::HeldChildren held(tree);
    std::vector<nodes3d::Node3D> placed;
    const nodes3d::Node3D root = ModelInstancer3D::instantiate(model, tree, parent, std::move(properties), scene.value_or(model.getScene()), types, placed);
    add({.state = model.state.get(), .alive = model.state, .root = root, .nodes = std::move(placed), .scene = scene ? std::optional(model.getScenes()[*scene].name) : std::nullopt});
    follow(tree);
    held.announce();
    return root;
}

// The copies that went leave the list as copies join it, so it never holds more than twice the copies that live.
void ModelCopies3D::add(Copy copy) {
    if (copies.size() == copies.capacity()) {
        std::erase_if(copies, [](const Copy& held) { return held.alive.expired() || !held.root.isValid(); });
        rootsCurrent = false;
    }

    // The listener holds the model until the root goes or its tree does, so an app that keeps the root alone still runs the graphs, the clips and the variants of the file.
    static_cast<void>(copy.root.on(nodes::NodeEvent::Destroyed, [model = copy.alive.lock()](const nodes::Node&) {}, {.owner = lifetime.getLifetime()}));
    copy.keys = ModelRoot3D::of(copy.root);
    roots.insert_or_assign(copy.keys, copies.size());
    if (const std::shared_ptr<Model3D::State> model = copy.alive.lock()) {
        media.videos.add(Model3D(model), copy.root);
        placeSounds(Model3D(model), copy);
    }

    copies.push_back(std::move(copy));
}

void ModelCopies3D::placeSounds(const Model3D& model, const Copy& copy) const {
    const std::optional<std::size_t> scene = copy.scene ? model.findScene(*copy.scene) : std::nullopt;
    media.voices.place(model, copy.root, copy.nodes, scene.value_or(model.getScene()));
}

// A tree that went leaves a connection without a signal, whose place a new tree at the same address takes.
void ModelCopies3D::follow(nodes3d::NodeTree3D& tree) {
    core::Connection& clones = trees[&tree];
    if (clones.isConnected()) {
        return;
    }

    clones = tree.cloned.connect([this](const nodes::Node& from, const nodes::Node& clone) { addClone(from, clone); }, {.owner = lifetime.getLifetime()});
    std::erase_if(trees, [](const auto& entry) { return !entry.second.isConnected(); });
}

// The clone holds the nodes that the copy had when the tree copied it, so a clone placed inside its own source stands after the children that both share.
void ModelCopies3D::addClone(const nodes::Node& from, const nodes::Node& clone) {
    const Copy* source = find(ModelRoot3D::of(nodes3d::Node3D::from(from)));
    if (source == nullptr) {
        return;
    }

    std::unordered_map<std::uint64_t, nodes::Node> matches;
    std::vector<std::pair<nodes::Node, nodes::Node>> pairs{{from, clone}};
    while (!pairs.empty()) {
        const auto [original, copied] = pairs.back();
        pairs.pop_back();
        matches.emplace(original.getKey(), copied);
        const std::vector<nodes::Node> originals = original.getChildren();
        const std::vector<nodes::Node> made = copied.getChildren();
        for (std::size_t child = 0; child < originals.size() && child < made.size(); ++child) {
            pairs.emplace_back(originals[child], made[child]);
        }
    }

    Copy copy{.state = source->state, .alive = source->alive, .root = nodes3d::Node3D::from(clone), .nodes = std::vector<nodes3d::Node3D>(source->nodes.size()), .variant = source->variant, .scene = source->scene, .animated = source->animated};
    for (std::size_t node = 0; node < copy.nodes.size(); ++node) {
        const auto match = source->nodes[node].isValid() ? matches.find(source->nodes[node].getKey()) : matches.end();
        if (match != matches.end()) {
            copy.nodes[node] = nodes3d::Node3D::from(match->second);
        }
    }

    for (auto& [material, own] : copy.animated) {
        const Material3D separate = Material3D::create(own.getOptions());
        replaceMaterial(copy, own, separate);
        own = separate;
    }

    add(std::move(copy));
}

// The content that the model had stays only in `previous` while its copies and the trees move to the new one, and the copies show the materials of the file again before they do. The nodes that the file lost go and the listeners hear of the ones it gained once every copy stands, so no code of the app runs among the copies.
void ModelCopies3D::reload(Model3D& model, const Model3D& fresh, nodes::NodesPlugin* nodes) {
    for (Copy& copy : copies) {
        if (copy.state == model.state.get()) {
            restoreMaterials(copy);
        }
    }

    const Model3D previous = model.take(fresh);
    const Change change(previous, model, types);
    std::erase_if(copies, [](const Copy& copy) { return copy.alive.expired() || !copy.root.isValid(); });
    rootsCurrent = false;
    std::map<std::shared_ptr<nodes::NodeTree>, nodes::NodeTree::HeldChildren> held;
    std::vector<nodes3d::Node3D> lost;
    for (Copy& copy : copies) {
        if (copy.state != model.state.get()) {
            continue;
        }

        nodes::NodeTree& tree = copy.root.getTree();
        held.try_emplace(tree.shared_from_this(), tree);
        change.refreshCopy(copy, lost);
        if (copy.variant.empty()) {
            continue;
        }

        const std::optional<std::size_t> variant = model.findMaterialVariant(copy.variant);
        if (!variant) {
            core::Log::warning("The model \"{}\" lost the variant \"{}\" of its materials, so its copies that showed it show the materials of the file.", model.getFile(), copy.variant);
            copy.variant.clear();
        }

        showVariant(copy, model, variant);
    }

    std::vector<nodes3d::Node3D> placed;
    for (const Copy& copy : copies) {
        if (copy.state == model.state.get()) {
            placed.push_back(copy.root);
            placeSounds(model, copy);
        }
    }

    media.videos.reload(previous, model, placed);
    if (nodes != nullptr) {
        nodes->forEachTree(false, [&change](nodes::NodeTree& tree) { change.refreshTree(tree); });
    }

    for (nodes3d::Node3D& node : lost) {
        if (node.isValid()) {
            node.destroy();
        }
    }

    for (auto& [tree, children] : held) {
        children.announce();
    }
}

void ModelCopies3D::setVariant(const nodes3d::Node3D& root, std::string_view variant) {
    Copy& copy = copies[findCopy(root)];
    const Model3D model(copy.alive.lock());
    std::optional<std::size_t> found;
    if (!variant.empty()) {
        found = model.findMaterialVariant(variant);
        if (!found) {
            throw std::invalid_argument(std::format("The model \"{}\" has no variant \"{}\" of its materials. Pick one of the names of its \"materialVariants\".", model.getFile(), variant));
        }
    }

    std::vector<std::pair<std::size_t, Material3D>> animated = copy.animated;
    restoreMaterials(copy);
    showVariant(copy, model, found);
    copy.variant = variant;
    for (const auto& [material, own] : animated) {
        replaceMaterial(copy, model.getMaterials()[material], own);
    }

    copy.animated = std::move(animated);
}

const std::string& ModelCopies3D::getVariant(const nodes3d::Node3D& root) const {
    return copies[findCopy(root)].variant;
}

std::size_t ModelCopies3D::findCopy(const nodes3d::Node3D& root) const {
    const auto found = std::ranges::find_if(copies, [&root](const Copy& copy) { return copy.root == root && copy.root.isValid() && !copy.alive.expired(); });
    if (found == copies.end()) {
        throw std::invalid_argument("The node is not the root of a copy of a model that lives. Pass the node that \"instantiate\" returned.");
    }

    return static_cast<std::size_t>(found - copies.begin());
}

// Each slot of each mesh of the copy takes the material of the variant, unless the component holds a material there that the app gave it.
void ModelCopies3D::showVariant(const Copy& copy, const Model3D& model, std::optional<std::size_t> variant) const {
    const std::span<const ModelData3D::Node> nodes = model.getNodes();
    for (std::size_t node = 0; node < copy.nodes.size() && node < nodes.size(); ++node) {
        const nodes3d::Node3D& placed = copy.nodes[node];
        const std::optional<std::size_t> mesh = nodes[node].mesh;
        if (!mesh || !placed.isValid()) {
            continue;
        }

        const nodes::Component component = placed.findComponent(types.mesh);
        if (!component.isValid()) {
            continue;
        }

        const nodes::ComponentStore::Place place = placed.getTree().getComponents().locate(placed, *types.mesh);
        const MeshComponent3D::Entry& entry = static_cast<const MeshComponent3D::Pool&>(place.pool).at(place.index);
        const std::span<const Material3D> slots = variant ? model.getMeshMaterials(*mesh, *variant) : model.getMeshMaterials(*mesh);
        std::vector<Material3D> materials = entry.materials;
        for (std::size_t slot = 0; slot < materials.size() && slot < slots.size(); ++slot) {
            if (ownsMaterial(model, materials[slot])) {
                materials[slot] = slots[slot];
            }
        }

        MeshComponent3D::setMesh(component, entry.mesh, std::move(materials));
    }
}

Material3D ModelCopies3D::getAnimatedMaterial(const ModelRoot3D& root, std::size_t material) {
    Copy& copy = findAnimatedCopy(root);
    if (const auto animated = std::ranges::find(copy.animated, material, &std::pair<std::size_t, Material3D>::first); animated != copy.animated.end()) {
        return animated->second;
    }

    const Material3D original = getFileMaterial(copy, material);
    Material3D own = Material3D::create(original.getOptions());
    replaceMaterial(copy, original, own);
    copy.animated.emplace_back(material, own);
    return own;
}

Material3D ModelCopies3D::getFileMaterial(const ModelRoot3D& root, std::size_t material) {
    return getFileMaterial(findAnimatedCopy(root), material);
}

Material3D ModelCopies3D::getShownMaterial(const ModelRoot3D& root, std::size_t material) {
    const Copy& copy = findAnimatedCopy(root);
    const auto animated = std::ranges::find(copy.animated, material, &std::pair<std::size_t, Material3D>::first);
    return animated != copy.animated.end() ? animated->second : getFileMaterial(copy, material);
}

std::optional<ModelCopies3D::Placed> ModelCopies3D::findPlaced(const nodes3d::Node3D& root) {
    const Copy* copy = root.isValid() ? find(ModelRoot3D::of(root)) : nullptr;
    if (copy == nullptr) {
        return std::nullopt;
    }

    return Placed{.model = Model3D(copy->alive.lock()), .nodes = copy->nodes};
}

// A copy that holds another one knows the nodes of its own file alone, so the search goes on past a copy that did not place the node.
bool ModelCopies3D::allows(const nodes3d::Node3D& node, ModelNodes3D::Action action) {
    for (nodes3d::Node3D holder = node; holder.isValid(); holder = holder.getParent()) {
        const Copy* copy = find(ModelRoot3D::of(holder));
        const auto placed = copy != nullptr ? std::ranges::find(copy->nodes, node) : std::vector<nodes3d::Node3D>::const_iterator{};
        if (copy == nullptr || placed == copy->nodes.end()) {
            continue;
        }

        const Model3D model(copy->alive.lock());
        std::optional<std::size_t> index = static_cast<std::size_t>(placed - copy->nodes.begin());
        while (index) {
            const ModelData3D::Node& mark = model.getNodes()[*index];
            if (!(action == ModelNodes3D::Action::Hover ? mark.hoverable : mark.selectable)) {
                return false;
            }

            index = mark.parent;
        }

        return true;
    }

    return true;
}

ModelCopies3D::Copy* ModelCopies3D::find(const ModelRoot3D& root) {
    if (!rootsCurrent) {
        roots.clear();
        for (std::size_t index = 0; index < copies.size(); ++index) {
            roots.insert_or_assign(copies[index].keys, index);
        }

        rootsCurrent = true;
    }

    const auto found = roots.find(root);
    const bool lives = found != roots.end() && copies[found->second].root.isValid() && !copies[found->second].alive.expired();
    return lives ? &copies[found->second] : nullptr;
}

ModelCopies3D::Copy& ModelCopies3D::findAnimatedCopy(const ModelRoot3D& root) {
    Copy* copy = find(root);
    if (copy == nullptr) {
        throw std::invalid_argument("A clip animates a material of a model on a node that is no root of a copy of a model that lives. Play the clips of a model on the animator of the copy that \"instantiate\" places.");
    }

    return *copy;
}

Material3D ModelCopies3D::getFileMaterial(const Copy& copy, std::size_t material) {
    const Model3D model(copy.alive.lock());
    if (material >= model.getMaterials().size()) {
        throw std::invalid_argument(std::format("A clip animates material {} of the model \"{}\", which has {} materials. Export the model again from the tool that made it, so its animations name its own materials.", material, model.getFile(), model.getMaterials().size()));
    }

    return model.getMaterials()[material];
}

void ModelCopies3D::restoreMaterials(Copy& copy) const {
    if (copy.animated.empty()) {
        return;
    }

    const std::shared_ptr<Model3D::State> state = copy.alive.lock();
    if (state) {
        const Model3D model(state);
        for (const auto& [material, own] : copy.animated) {
            if (material < model.getMaterials().size()) {
                replaceMaterial(copy, own, model.getMaterials()[material]);
            }
        }
    }

    copy.animated.clear();
}

// Each slot of each mesh of the copy that holds `from` takes `to`.
void ModelCopies3D::replaceMaterial(const Copy& copy, const Material3D& from, const Material3D& to) const {
    for (const nodes3d::Node3D& placed : copy.nodes) {
        if (!placed.isValid()) {
            continue;
        }

        const nodes::Component component = placed.findComponent(types.mesh);
        if (!component.isValid()) {
            continue;
        }

        const nodes::ComponentStore::Place place = placed.getTree().getComponents().locate(placed, *types.mesh);
        const MeshComponent3D::Entry& entry = static_cast<const MeshComponent3D::Pool&>(place.pool).at(place.index);
        if (std::ranges::find(entry.materials, from) == entry.materials.end()) {
            continue;
        }

        std::vector<Material3D> materials = entry.materials;
        std::ranges::replace(materials, from, to);
        MeshComponent3D::setMesh(component, entry.mesh, std::move(materials));
    }
}

bool ModelCopies3D::ownsMaterial(const Model3D& model, const Material3D& material) {
    if (std::ranges::find(model.getMaterials(), material) != model.getMaterials().end()) {
        return true;
    }

    for (std::size_t mesh = 0; mesh < model.getMeshes().size(); ++mesh) {
        const std::span<const Material3D> slots = model.getMeshMaterials(mesh);
        if (std::ranges::find(slots, material) != slots.end()) {
            return true;
        }
    }

    return false;
}

ModelCopies3D::Change::Change(const Model3D& previous, const Model3D& current, const ModelInstancer3D::Types& kinds) : before(previous), after(current), types(kinds), previousKeys(getKeys(previous)), currentKeys(getKeys(current)) {
    for (std::size_t node = 0; node < previousKeys.size(); ++node) {
        previousNodes.emplace(previousKeys[node], node);
    }

    for (std::size_t node = 0; node < currentKeys.size(); ++node) {
        currentNodes.emplace(currentKeys[node], node);
    }
}

// The nodes that stay take their parts of the new file first, and the nodes that the file gained join after them, under the nodes of their parents.
void ModelCopies3D::Change::refreshCopy(Copy& copy, std::vector<nodes3d::Node3D>& lost) const {
    std::vector<nodes3d::Node3D> placed(after.getNodes().size());
    refreshNodes(copy, placed, lost);
    placeNodes(copy, placed);
    copy.nodes = std::move(placed);
    const bool wasAnimated = before.getSkeleton() || !before.getClips().empty();
    const bool isAnimated = after.getSkeleton() || !after.getClips().empty();
    if (types.animator && isAnimated && !wasAnimated && !copy.root.findComponent(types.animator).isValid()) {
        addAnimator(copy.root);
    }

    refreshBehavior(copy.root);
}

// A node that turned into a bone or stopped being one keeps what it was, since its place in the copy changes with it.
void ModelCopies3D::Change::refreshNodes(const Copy& copy, std::vector<nodes3d::Node3D>& placed, std::vector<nodes3d::Node3D>& lost) const {
    for (std::size_t from = 0; from < copy.nodes.size() && from < previousKeys.size(); ++from) {
        const nodes3d::Node3D& node = copy.nodes[from];
        const auto found = currentNodes.find(previousKeys[from]);
        if (found == currentNodes.end()) {
            lost.push_back(node);
            continue;
        }

        const std::size_t to = found->second;
        if (before.getNodes()[from].bone != after.getNodes()[to].bone) {
            core::Log::warning("The node \"{}\" of the model \"{}\" turned into a bone or stopped being one, so the copies of the model keep it as it was. Place the model again to show it.", previousKeys[from], after.getFile());
            continue;
        }

        if (node.isValid()) {
            placed[to] = node;
            refreshNode(from, to, node);
        }
    }
}

// The nodes join in the order of a walk from the roots of the scene of the copy, so a node that the file gained joins under the node of its parent, and its new descendants join with it. A bone that gained a part, such as a mesh, gains the node that follows it.
void ModelCopies3D::Change::placeNodes(const Copy& copy, std::vector<nodes3d::Node3D>& placed) const {
    const std::optional<std::size_t> scene = copy.scene ? after.findScene(*copy.scene) : after.getScene();
    if (!scene) {
        core::Log::warning("The model \"{}\" lost the scene \"{}\", so its copies that show it gain no nodes of the new file.", after.getFile(), *copy.scene);
        return;
    }

    const std::span<const ModelData3D::Node> nodes = after.getNodes();
    const std::vector<std::size_t>& starts = after.getScenes()[*scene].roots;
    std::vector<std::size_t> walk(starts.rbegin(), starts.rend());
    while (!walk.empty()) {
        const std::size_t node = walk.back();
        walk.pop_back();
        walk.insert(walk.end(), nodes[node].children.rbegin(), nodes[node].children.rend());
        const auto known = previousNodes.find(currentKeys[node]);
        const bool gainedFollower = known != previousNodes.end() && nodes[node].bone && before.getNodes()[known->second].bone && nodes[node].holdsParts();
        if (placed[node].isValid() || (known != previousNodes.end() && !gainedFollower)) {
            continue;
        }

        const std::optional<std::size_t> parent = nodes[node].parent;
        if (parent && !nodes[*parent].bone && !placed[*parent].isValid()) {
            core::Log::warning("The node \"{}\" that the model \"{}\" gained hangs from a node that the app took out of a copy of the model, so that copy shows it once the app places the model again.", currentKeys[node], after.getFile());
            continue;
        }

        ModelInstancer3D::placeNode(after, node, copy.root, types, placed);
    }
}

// A node that stays keeps its transform and the components that the app gave it, and takes the parts of the new file: its mesh, and its camera and light once the file gains them, which the app may have changed since and so keep their values. A part that the app removed stays away. The baked light around it is that of the new file, unless the app changed or removed it or gave the node its own.
void ModelCopies3D::Change::refreshNode(std::size_t from, std::size_t to, const nodes3d::Node3D& node) const {
    const ModelData3D::Node& was = before.getNodes()[from];
    const ModelData3D::Node& is = after.getNodes()[to];
    refreshMesh(from, to, node);
    refreshStrokes(from, to, node);

    nodes::Component camera = node.findComponent(types.camera);
    if (is.camera && !was.camera && !camera.isValid()) {
        ModelInstancer3D::addCamera(after, to, node, types);
    } else if (!is.camera && was.camera && camera.isValid()) {
        camera.remove();
    }

    nodes::Component light = node.findComponent(types.light);
    if (is.light && !was.light && !light.isValid()) {
        ModelInstancer3D::addLight(after, to, node, types);
    } else if (!is.light && was.light && light.isValid()) {
        light.remove();
    }

    refreshBox<LightProbeGridComponent3D>(node, types.lightProbeGrid, was.lightProbes, is.lightProbes);
    refreshBox<ReflectionProbeComponent3D>(node, types.reflectionProbe, was.reflectionProbe, is.reflectionProbe);
}

template <typename Type, typename Value> void ModelCopies3D::Change::refreshBox(const nodes3d::Node3D& node, const std::shared_ptr<const nodes::ComponentType>& type, const std::optional<Value>& was, const std::optional<Value>& is) {
    nodes::Component component = node.findComponent(type);
    const bool untouched = was ? component.isValid() && Type::Pool::get(component) == *was : !component.isValid();
    if (!untouched) {
        return;
    }

    if (is) {
        Type::Pool::set(component.isValid() ? component : node.addComponent(type), *is);
    } else if (component.isValid()) {
        component.remove();
    }
}

// The weights of the morph targets, the copies of the mesh and its place in the light map start again from those of the new file, unless the app changed them, and the weights only while the count of the targets stays.
void ModelCopies3D::Change::refreshMesh(std::size_t from, std::size_t to, const nodes3d::Node3D& node) const {
    const ModelData3D::Node& was = before.getNodes()[from];
    const ModelData3D::Node& is = after.getNodes()[to];
    nodes::Component component = node.findComponent(types.mesh);
    if (!is.mesh) {
        if (was.mesh && component.isValid()) {
            component.remove();
        }

        return;
    }

    if (!component.isValid()) {
        const bool shown = was.mesh && (before.getMeshes()[*was.mesh].isValid() || before.getSplats(*was.mesh));
        if (!shown) {
            ModelInstancer3D::addMesh(after, to, node, types);
        }

        return;
    }

    // A mesh without triangles draws the cloud of the new file, which takes no copies, or nothing once the file has none.
    if (!after.getMeshes()[*is.mesh].isValid()) {
        if (const std::optional<Splats3D>& splats = after.getSplats(*is.mesh)) {
            MeshComponent3D::setCopies(component, std::nullopt);
            MeshComponent3D::setSplats(component, *splats);
        } else {
            component.remove();
        }

        return;
    }

    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *types.mesh);
    const MeshComponent3D::Entry& entry = static_cast<const MeshComponent3D::Pool&>(place.pool).at(place.index);
    const std::vector<float> held = entry.weights;
    const std::vector<float> starts = getStartWeights(after, to);
    const bool weightsKept = was.mesh && held != getStartWeights(before, from) && held.size() == starts.size();
    const bool copiesKept = was.mesh && entry.copies != ModelInstancer3D::getCopies(was);
    const bool bakedKept = was.mesh && entry.settings.lightMapPlace != ModelInstancer3D::getLightMapPlace(was);
    const std::shared_ptr<const animation3d::Skin3D> skin = is.skin ? after.getSkins()[*is.skin] : nullptr;
    const bool skinChanged = skin != entry.skin;
    MeshComponent3D::setMesh(component, after.getMeshes()[*is.mesh], getMaterials(*is.mesh, entry.materials));
    if (skinChanged) {
        MeshComponent3D::setSkin(component, skin);
    }

    MeshComponent3D::setMorphWeights(component, weightsKept ? held : starts);
    if (!copiesKept) {
        MeshComponent3D::setCopies(component, ModelInstancer3D::getCopies(is));
    }

    if (!bakedKept) {
        component.set("lightMapPlace", core::Variant::fromVec4(ModelInstancer3D::getLightMapPlace(is)));
    }
}

// A clip that an animator starts again may key a track of a plugin, which may run code of the app while it tells its rest, so the animators take the new file once nothing walks the components.
void ModelCopies3D::Change::refreshTree(nodes::NodeTree& tree) const {
    std::vector<animation3d::Animator3D> animators;
    nodes::ComponentStore& components = tree.getComponents();
    for (std::size_t place = 0; place < components.getColumnCount(); ++place) {
        const nodes::ComponentStore::Column column = components.getColumn(place);
        const nodes::ComponentType* type = &column.pool.getType();
        if (type == types.mesh.get()) {
            refreshMeshes(column.pool);
            continue;
        }

        if (type == types.lines.get()) {
            refreshLines(column.pool);
            continue;
        }

        if (type == types.points.get()) {
            refreshPoints(column.pool);
            continue;
        }

        if (type == types.pointCloud.get()) {
            refreshPointClouds(column.pool);
            continue;
        }

        if (type != types.animator.get()) {
            continue;
        }

        for (std::size_t slot = 0; slot < column.indices.size(); ++slot) {
            if (column.indices[slot] != nodes::ComponentStore::kAbsent) {
                const nodes::Node node = tree.getNodeAt(static_cast<std::uint32_t>(slot));
                animators.emplace_back(nodes::Component(node, types.animator));
            }
        }
    }

    for (const animation3d::Animator3D& animator : animators) {
        refreshAnimator(animator);
    }
}

void ModelCopies3D::Change::refreshStrokes(std::size_t from, std::size_t to, const nodes3d::Node3D& node) const {
    nodes::Component lineComponent = node.findComponent(types.lines);
    if (!ModelInstancer3D::getLines(before, from)) {
        ModelInstancer3D::addLines(after, to, node, types);
    } else if (lineComponent.isValid()) {
        if (const std::shared_ptr<const LineData3D> lines = ModelInstancer3D::getLines(after, to)) {
            LineComponent3D::setData(lineComponent, lines);
        } else {
            lineComponent.remove();
        }
    }

    nodes::Component pointComponent = node.findComponent(types.points);
    if (!ModelInstancer3D::getPoints(before, from)) {
        ModelInstancer3D::addPoints(after, to, node, types);
    } else if (pointComponent.isValid()) {
        if (const std::shared_ptr<const PointData3D> points = ModelInstancer3D::getPoints(after, to)) {
            PointComponent3D::setData(pointComponent, points);
        } else {
            pointComponent.remove();
        }
    }

    nodes::Component cloudComponent = node.findComponent(types.pointCloud);
    if (!ModelInstancer3D::getPointCloud(before, from)) {
        ModelInstancer3D::addPointCloud(after, to, node, types);
    } else if (cloudComponent.isValid()) {
        if (const std::shared_ptr<const PointCloudData3D> cloud = ModelInstancer3D::getPointCloud(after, to)) {
            PointCloudComponent3D::setData(cloudComponent, cloud);
        } else {
            cloudComponent.remove();
        }
    }
}

void ModelCopies3D::Change::refreshLines(nodes::ComponentPool& components) const {
    auto& pool = static_cast<LineComponent3D::Pool&>(components);
    const std::size_t meshes = std::min(before.getMeshes().size(), after.getMeshes().size());
    for (std::size_t index = 0; index < pool.size(); ++index) {
        std::shared_ptr<const LineData3D>& data = pool.getSource(index).data;
        for (std::size_t mesh = 0; data && mesh < meshes; ++mesh) {
            if (before.getLines(mesh) == data) {
                data = after.getLines(mesh);
                pool.apply(index);
                break;
            }
        }
    }
}

void ModelCopies3D::Change::refreshPoints(nodes::ComponentPool& components) const {
    auto& pool = static_cast<PointComponent3D::Pool&>(components);
    const std::size_t meshes = std::min(before.getMeshes().size(), after.getMeshes().size());
    for (std::size_t index = 0; index < pool.size(); ++index) {
        std::shared_ptr<const PointData3D>& data = pool.getSource(index).data;
        for (std::size_t mesh = 0; data && mesh < meshes; ++mesh) {
            if (before.getPoints(mesh) == data) {
                data = after.getPoints(mesh);
                pool.apply(index);
                break;
            }
        }
    }
}

void ModelCopies3D::Change::refreshPointClouds(nodes::ComponentPool& components) const {
    auto& pool = static_cast<PointCloudComponent3D::Pool&>(components);
    const std::size_t meshes = std::min(before.getMeshes().size(), after.getMeshes().size());
    for (std::size_t index = 0; index < pool.size(); ++index) {
        std::shared_ptr<const PointCloudData3D>& data = pool.getSource(index).data;
        for (std::size_t mesh = 0; data && mesh < meshes; ++mesh) {
            if (before.getPointCloud(mesh) == data) {
                data = after.getPointCloud(mesh);
                pool.apply(index);
                break;
            }
        }
    }
}

// A component outside the copies that shows a mesh of the model, which the app gave it, takes the mesh of the same place in the new file, and keeps it when the new file has fewer meshes.
void ModelCopies3D::Change::refreshMeshes(nodes::ComponentPool& components) const {
    auto& pool = static_cast<MeshComponent3D::Pool&>(components);
    const std::span<const Mesh3D> previous = before.getMeshes();
    const std::span<const Mesh3D> meshes = after.getMeshes();
    for (std::size_t index = 0; index < pool.size(); ++index) {
        const MeshComponent3D::Entry& entry = pool.at(index);
        const auto found = std::ranges::find(previous, entry.mesh);
        const auto mesh = static_cast<std::size_t>(found - previous.begin());
        if (found == previous.end() || mesh >= meshes.size()) {
            continue;
        }

        const bool targetsChanged = previous[mesh].getMorphReaches().size() != meshes[mesh].getMorphReaches().size();
        std::shared_ptr<const animation3d::Skin3D> skin = getSkin(entry.skin);
        const bool skinChanged = skin != entry.skin;
        pool.setMesh(index, meshes[mesh], getMaterials(mesh, entry.materials));
        if (skinChanged) {
            pool.setSkin(index, std::move(skin));
        }

        if (targetsChanged) {
            pool.setMorphWeights(index, after.getMeshWeights(mesh));
        }
    }
}

// An animator that holds the skeleton of the model takes the new skeleton, and each clip of the model that it holds gives way to the clip of the same name in the new file, or goes when the file lost it.
void ModelCopies3D::Change::refreshAnimator(animation3d::Animator3D animator) const {
    if (!animator.isValid()) {
        return;
    }
    if (before.getSkeleton() != nullptr && animator.getSkeleton() == before.getSkeleton()) {
        animator.setSkeleton(after.getSkeleton());
    }

    const std::span<const std::shared_ptr<const animation3d::Clip3D>> previous = before.getClips();
    const std::vector<std::shared_ptr<const animation3d::Clip3D>> held = animator.getClips();
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : held) {
        if (std::ranges::find(previous, clip) == previous.end()) {
            continue;
        }
        if (!animator.isValid()) {
            return;
        }

        animator.removeClip(clip->getName());
        if (std::shared_ptr<const animation3d::Clip3D> replacement = findClip(clip->getName())) {
            animator.addClip(std::move(replacement));
        }
    }
}

// A copy of a file that gained its first skeleton or clips takes an animator on its root, as a copy placed from the new file has.
void ModelCopies3D::Change::addAnimator(const nodes3d::Node3D& root) const {
    animation3d::Animator3D animator(root.addComponent(types.animator));
    if (after.getSkeleton()) {
        animator.setSkeleton(after.getSkeleton());
    }

    for (const std::shared_ptr<const animation3d::Clip3D>& clip : after.getClips()) {
        animator.addClip(clip);
    }
}

// A file that gained its first behavior graph runs it in the copies that stand, and one that lost its last stops them.
void ModelCopies3D::Change::refreshBehavior(const nodes3d::Node3D& root) const {
    if (before.getBehaviors().empty() == after.getBehaviors().empty()) {
        return;
    }

    nodes::Component behavior = root.findComponent(types.behavior);
    if (after.getBehaviors().empty() && behavior.isValid()) {
        behavior.remove();
    } else if (!after.getBehaviors().empty() && !behavior.isValid()) {
        static_cast<void>(root.addComponent(types.behavior));
    }
}

// Each slot takes the material of the new file, unless the component holds a material there that the app gave it.
std::vector<Material3D> ModelCopies3D::Change::getMaterials(std::size_t mesh, const std::vector<Material3D>& held) const {
    const std::span<const Material3D> slots = after.getMeshMaterials(mesh);
    std::vector<Material3D> materials(slots.begin(), slots.end());
    for (std::size_t slot = 0; slot < materials.size() && slot < held.size(); ++slot) {
        if (!ownsMaterial(before, held[slot])) {
            materials[slot] = held[slot];
        }
    }

    return materials;
}

std::vector<float> ModelCopies3D::Change::getStartWeights(const Model3D& model, std::size_t node) const {
    const ModelData3D::Node& source = model.getNodes()[node];
    if (!source.weights.empty() || !source.mesh) {
        return source.weights;
    }

    const std::span<const float> weights = model.getMeshWeights(*source.mesh);
    return {weights.begin(), weights.end()};
}

std::shared_ptr<const animation3d::Skin3D> ModelCopies3D::Change::getSkin(const std::shared_ptr<const animation3d::Skin3D>& held) const {
    const std::span<const std::shared_ptr<const animation3d::Skin3D>> previous = before.getSkins();
    const auto found = std::ranges::find(previous, held);
    if (held == nullptr || found == previous.end()) {
        return held;
    }

    const auto skin = static_cast<std::size_t>(found - previous.begin());
    return skin < after.getSkins().size() ? after.getSkins()[skin] : nullptr;
}

std::shared_ptr<const animation3d::Clip3D> ModelCopies3D::Change::findClip(const std::string& name) const {
    for (const std::shared_ptr<const animation3d::Clip3D>& clip : after.getClips()) {
        if (clip->getName() == name) {
            return clip;
        }
    }

    return nullptr;
}

std::vector<std::string> ModelCopies3D::Change::getKeys(const Model3D& model) {
    std::vector<std::string> keys;
    std::unordered_map<std::string, std::size_t> counts;
    for (std::size_t node = 0; node < model.getNodes().size(); ++node) {
        const std::string path = getPath(model, node);
        const std::size_t count = counts[path]++;
        keys.push_back(count == 0 ? path : path + "#" + std::to_string(count));
    }

    return keys;
}

std::string ModelCopies3D::Change::getPath(const Model3D& model, std::size_t node) {
    const std::span<const ModelData3D::Node> nodes = model.getNodes();
    std::string path = nodes[node].name;
    for (std::optional<std::size_t> parent = nodes[node].parent; parent; parent = nodes[*parent].parent) {
        path = nodes[*parent].name + "/" + path;
    }

    return path;
}

} // namespace haylen::graphics3d
