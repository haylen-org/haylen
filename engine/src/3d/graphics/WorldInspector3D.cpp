#include "3d/graphics/WorldInspector3D.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/DebugShapes3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/World.hpp"

namespace haylen::graphics3d {

WorldInspector3D::WorldInspector3D(nodes::NodesPlugin& nodesPlugin, const core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<const LightComponent3D> lightType) : plugin(nodesPlugin), meshes(std::move(meshType)), lights(std::move(lightType)), nodeType(types.get<nodes3d::Node3D>()), meshInspector(types.get<Material3D>()) {}

void WorldInspector3D::summarize(std::string& value) {
    std::size_t count = 0;
    plugin.forEachWorld([&count](const nodes::World& world) { count += world.findTree(nodes::Dimension::ThreeD) ? 1U : 0U; });
    if (count == 0) {
        value = "Empty";
    } else {
        debug::Inspector::appendCount(value, count, "world", "worlds");
    }
}

void WorldInspector3D::list(std::span<const std::string> path, debug::Inspector::Listing& listing) {
    if (path.empty()) {
        debug::Inspector::Writer entries(listing);
        listWorlds(entries);
        return;
    }

    const Place place = find(path.front());
    if (path.size() == 1) {
        debug::Inspector::Writer entries(listing);
        listWorld(place, entries);
        return;
    }

    const std::span<const std::string> keys = path.subspan(2);
    const bool listed = (path[1] == kNodes && listNodes(place, keys, listing)) || (path[1] == kInstances && listInstancesAt(place, keys, listing)) || (path[1] == kLights && listLightsAt(place, keys, listing));
    if (!listed) {
        refuse(path);
    }
}

void WorldInspector3D::set(std::span<const std::string> path, std::string_view text) {
    if (path.size() < 2) {
        refuse(path);
    }

    const Place place = find(path.front());
    if (path.size() == 2 && place.render && (path[1] == kTime || path[1] == kTimeScale)) {
        std::array<float, 1> number{};
        if (!debug::Inspector::readNumbers(text, number)) {
            throw std::invalid_argument(std::format("The value \"{}\" of a world takes a number, not \"{}\".", path[1], text));
        }

        if (path[1] == kTime) {
            place.render->setTime(static_cast<double>(number.front()));
        } else {
            place.render->setTimeScale(number.front());
        }

        return;
    }

    const std::span<const std::string> keys = path.subspan(2);
    const bool written = (path[1] == kNodes && setNode(place, keys, text)) || (path[1] == kInstances && setInstance(place, keys, text)) || (path[1] == kLights && setLight(place, keys, text));
    if (!written) {
        refuse(path);
    }
}

// A path under a component, a mesh or a material marks what holds it. A path that leads nowhere, such as one of a node that is gone, marks nothing.
void WorldInspector3D::highlight(std::span<const std::string> path) {
    selection = {};
    if (path.size() < 3) {
        return;
    }

    std::optional<Place> found;
    try {
        found = find(path.front());
    } catch (const std::invalid_argument&) {
        return;
    }

    selection.render = found->render;
    if (path[1] == kNodes) {
        selection.node = reach(*found->tree, path.subspan(2)).node;
    } else if (path[1] == kInstances && found->render) {
        selection.instance = findInstance(*found->render, path[2]).value_or(MeshInstance3D{});
    } else if (path[1] == kLights && found->render) {
        selection.light = findLight(*found->render, path[2]).value_or(LightInstance3D{});
    }
}

void WorldInspector3D::mark(DebugDraw3D& draw) const {
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (!world || world != selection.render.lock()) {
        return;
    }

    if (selection.node.isValid()) {
        markNode(draw, selection.node);
    } else if (world->contains(selection.instance)) {
        DebugShapes3D::drawBounds(draw, *world, selection.instance, kAccent, kMarkStyle);
    } else if (world->containsLight(selection.light)) {
        DebugShapes3D::drawLight(draw, world->getLight(selection.light), kAccent, kMarkStyle);
    }
}

WorldInspector3D::Place WorldInspector3D::find(std::string_view number) const {
    const std::optional<std::uint32_t> wanted = debug::Inspector::readIndex(number);
    Place place;
    // clang-format off
    plugin.forEachWorld([&place, &wanted](const nodes::World& world) {
        if (wanted == world.getNumber()) {
            place.tree = std::static_pointer_cast<nodes3d::NodeTree3D>(world.findTree(nodes::Dimension::ThreeD));
        }
    });
    // clang-format on
    if (!place.tree) {
        throw std::invalid_argument(std::format("The inspector finds no 3D world numbered \"{}\". The world may be gone.", number));
    }

    place.render = meshes->find(*place.tree);
    return place;
}

void WorldInspector3D::refuse(std::span<const std::string> path) {
    throw std::invalid_argument(std::format("The inspector finds nothing at \"{}.{}\". What the path names may be gone.", kName, debug::Inspector::joinPath(path)));
}

void WorldInspector3D::listWorlds(debug::Inspector::Writer& entries) const {
    // clang-format off
    plugin.forEachWorld([&entries](const nodes::World& world) {
        const std::shared_ptr<nodes::NodeTree> tree = world.findTree(nodes::Dimension::ThreeD);
        if (!tree || entries.isFull()) {
            return;
        }

        debug::Inspector::appendCount(entries.add(std::format("{}", world.getNumber()), "world", true).value, tree->size(), "node", "nodes");
    });
    // clang-format on
}

void WorldInspector3D::listWorld(const Place& place, debug::Inspector::Writer& entries) {
    debug::Inspector::appendCount(entries.add(kNodes, kNodes, true).value, place.tree->size(), "node", "nodes");
    if (!place.render) {
        return;
    }

    const RenderWorld3D& world = *place.render;
    debug::Inspector::appendCount(entries.add(kInstances, kInstances, true).value, world.size(), "instance", "instances");
    debug::Inspector::appendCount(entries.add(kLights, kLights, true).value, world.getLightCount(), "light", "lights");
    debug::Inspector::appendInteger(entries.add("decals", "integer", false).value, static_cast<std::int64_t>(world.getDecalCount()));
    debug::Inspector::appendInteger(entries.add("reflectionProbes", "integer", false).value, static_cast<std::int64_t>(world.getReflectionProbeCount()));
    debug::Inspector::appendInteger(entries.add("lightProbeGrids", "integer", false).value, static_cast<std::int64_t>(world.getLightProbeGridCount()));
    debug::Inspector::appendInteger(entries.add("fogVolumes", "integer", false).value, static_cast<std::int64_t>(world.getFogVolumeCount()));
    debug::Inspector::appendInteger(entries.add("occluders", "integer", false).value, static_cast<std::int64_t>(world.getOccluderCount()));
    debug::Inspector::Entry& time = entries.add(kTime, "number", false);
    debug::Inspector::appendNumber(time.value, world.getTime());
    time.editable = true;
    time.metadata.unit = "seconds";
    debug::Inspector::Entry& scale = entries.add(kTimeScale, "number", false);
    debug::Inspector::appendNumber(scale.value, world.getTimeScale());
    scale.editable = true;
}

void WorldInspector3D::listInstances(const RenderWorld3D& world, debug::Inspector::Writer& entries) {
    const RenderWorld3D::Instances instances = world.getInstances();
    for (std::size_t place = 0; place < instances.slots.size() && !entries.isFull(); ++place) {
        const std::string key = std::format("{}", instances.slots[place]);
        debug::Inspector::appendCount(entries.add(key, "instance", true).value, instances.meshes[place].getIndexCount() / 3, "triangle", "triangles");
    }
}

void WorldInspector3D::listLights(const RenderWorld3D& world, debug::Inspector::Writer& entries) {
    const std::span<const lighting3d::Light3D> shining = world.getLights();
    for (std::size_t place = 0; place < shining.size() && !entries.isFull(); ++place) {
        const std::string key = std::format("{}", world.getLightAt(place).slot);
        entries.add(key, "light", true).value = core::EnumNames<lighting3d::Light3D::Type>::name(shining[place].type);
    }
}

void WorldInspector3D::listChildren(const std::vector<nodes3d::Node3D>& children, debug::Inspector::Writer& entries) {
    for (const nodes3d::Node3D& child : children) {
        if (entries.isFull()) {
            return;
        }

        std::string& value = entries.add(makeKey(child), "node", true).value;
        if (const std::size_t count = child.getChildCount(); count > 0) {
            debug::Inspector::appendCount(value, count, "child", "children");
        }
    }
}

void WorldInspector3D::listNode(const nodes3d::Node3D& node, debug::Inspector::Writer& entries) {
    properties.list(nodeType, [this, &node](const core::TypeDescriptor::Property& property) { return nodeType.read(&node, property); }, entries);
    for (const nodes::Component& component : node.getComponents()) {
        if (!entries.isFull()) {
            entries.add(makeKey(component.getType()->getName()), "component", true);
        }
    }

    listChildren(node.getChildren(), entries);
}

void WorldInspector3D::listComponent(const nodes::Component& component, debug::Inspector::Writer& entries) {
    properties.list(component.getType()->getValues(), [&component](const core::TypeDescriptor::Property& property) { return component.get(property.getName()); }, entries);
    if (component.getType() != meshes) {
        return;
    }

    const MeshComponent3D::Entry& shown = MeshComponent3D::getEntry(component);
    if (shown.mesh.isValid()) {
        MeshInspector3D::addEntries(shown.mesh, shown.materials, entries);
    }
}

// The instance of a node takes its settings and its place from the node in every frame, so it names the node, where they are edited, in place of listing them.
void WorldInspector3D::listInstance(const Place& place, MeshInstance3D instance, debug::Inspector::Writer& entries) {
    const RenderWorld3D& world = *place.render;
    if (const std::optional<nodes3d::Node3D> node = meshes->findNode(world, instance)) {
        debug::Inspector::appendText(entries.add("node", "string", false).value, node->getPath(), debug::Inspector::kMaxValueText);
    } else {
        addVector(entries, kPosition, world.getTransform(instance).getTranslation(), "meters");
        const core::TypeDescriptor& type = meshes->getValues();
        const MeshComponent3D::Settings settings = readSettings(world, instance);
        properties.list(type, [&type, &settings](const core::TypeDescriptor::Property& property) { return type.read(&settings, property); }, entries);
    }

    debug::Inspector::appendInteger(entries.add("level", "integer", false).value, world.getLodLevel(instance));
    if (world.isBatched(instance)) {
        debug::Inspector::appendInteger(entries.add("copies", "integer", false).value, world.getBatch(instance).shown);
    }

    MeshInspector3D::addEntries(world.getMesh(instance), world.getMaterials(instance), entries);
}

// The path of a profile loads through the component of a node alone, so a light without a node only tells whether it has a profile.
void WorldInspector3D::listLight(const Place& place, LightInstance3D light, debug::Inspector::Listing& listing) {
    const lighting3d::Light3D& shining = place.render->getLight(light);
    debug::Inspector::Writer entries(listing);
    if (const nodes3d::Node3D node = lights->findNode(*place.tree, light); node.isValid()) {
        debug::Inspector::appendText(entries.add("node", "string", false).value, node.getPath(), debug::Inspector::kMaxValueText);
        return;
    }

    addVector(entries, kPosition, shining.position, "meters");
    addVector(entries, kDirection, shining.direction, "");
    const core::TypeDescriptor& type = lights->getValues();
    const LightComponent3D::Settings settings{.light = shining, .profile = shining.profile ? "Set by the app" : ""};
    const std::size_t first = 2;
    properties.list(type, [&type, &settings](const core::TypeDescriptor::Property& property) { return type.read(&settings, property); }, entries);
    const auto profile = std::ranges::find(listing.entries.begin() + first, listing.entries.end(), kProfile, &debug::Inspector::Entry::key);
    if (profile != listing.entries.end()) {
        profile->editable = false;
    }
}

bool WorldInspector3D::listNodes(const Place& place, std::span<const std::string> keys, debug::Inspector::Listing& listing) {
    if (keys.empty()) {
        debug::Inspector::Writer entries(listing);
        listChildren(place.tree->getRoots(), entries);
        return true;
    }

    const Reached reached = reach(*place.tree, keys);
    if (!reached.node.isValid()) {
        return false;
    }

    if (reached.rest.empty()) {
        debug::Inspector::Writer entries(listing);
        listNode(reached.node, entries);
        return true;
    }

    const std::optional<nodes::Component> component = findComponent(reached.node, reached.rest.front());
    if (!component) {
        return false;
    }

    if (reached.rest.size() == 1) {
        debug::Inspector::Writer entries(listing);
        listComponent(*component, entries);
        return true;
    }

    if (component->getType() != meshes) {
        return false;
    }

    // The inspector of meshes writes the listing itself, and the end of a second writer here would take out what it wrote.
    const MeshComponent3D::Entry& shown = MeshComponent3D::getEntry(*component);
    return shown.mesh.isValid() && meshInspector.list(shown.mesh, shown.materials, reached.rest.subspan(1), listing);
}

bool WorldInspector3D::listInstancesAt(const Place& place, std::span<const std::string> keys, debug::Inspector::Listing& listing) {
    if (!place.render) {
        return false;
    }

    const RenderWorld3D& world = *place.render;
    if (keys.empty()) {
        debug::Inspector::Writer entries(listing);
        listInstances(world, entries);
        return true;
    }

    const std::optional<MeshInstance3D> instance = findInstance(world, keys.front());
    if (!instance) {
        return false;
    }

    if (keys.size() == 1) {
        debug::Inspector::Writer entries(listing);
        listInstance(place, *instance, entries);
        return true;
    }

    return meshInspector.list(world.getMesh(*instance), world.getMaterials(*instance), keys.subspan(1), listing);
}

bool WorldInspector3D::listLightsAt(const Place& place, std::span<const std::string> keys, debug::Inspector::Listing& listing) {
    if (!place.render || keys.size() > 1) {
        return false;
    }

    if (keys.empty()) {
        debug::Inspector::Writer entries(listing);
        listLights(*place.render, entries);
        return true;
    }

    const std::optional<LightInstance3D> light = findLight(*place.render, keys.front());
    if (!light) {
        return false;
    }

    listLight(place, *light, listing);
    return true;
}

bool WorldInspector3D::setNode(const Place& place, std::span<const std::string> keys, std::string_view text) {
    Reached reached = reach(*place.tree, keys);
    if (!reached.node.isValid() || reached.rest.empty()) {
        return false;
    }

    if (reached.rest.size() == 1) {
        const core::TypeDescriptor::Property& property = debug::PropertyInspector::find(nodeType, reached.rest.front());
        nodeType.write(&reached.node, property, debug::PropertyInspector::read(property, text));
        return true;
    }

    std::optional<nodes::Component> component = findComponent(reached.node, reached.rest.front());
    if (!component) {
        return false;
    }

    if (reached.rest.size() == 2) {
        const core::TypeDescriptor::Property& property = debug::PropertyInspector::find(component->getType()->getValues(), reached.rest[1]);
        component->set(property.getName(), debug::PropertyInspector::read(property, text));
        return true;
    }

    return component->getType() == meshes && meshInspector.set(MeshComponent3D::getEntry(*component).materials, reached.rest.subspan(1), text);
}

bool WorldInspector3D::setInstance(const Place& place, std::span<const std::string> keys, std::string_view text) {
    const std::optional<MeshInstance3D> instance = place.render && keys.size() > 1 ? findInstance(*place.render, keys.front()) : std::nullopt;
    if (!instance) {
        return false;
    }

    RenderWorld3D& world = *place.render;
    if (keys.size() > 2) {
        return meshInspector.set(world.getMaterials(*instance), keys.subspan(1), text);
    }

    if (const std::optional<nodes3d::Node3D> node = meshes->findNode(world, *instance)) {
        throw std::invalid_argument(std::format("The instance belongs to the node \"{}\". Set the value in the node or in one of its components.", node->getPath()));
    }

    if (keys[1] == kPosition) {
        math::Mat4 transform = world.getTransform(*instance);
        const math::Vec3 position = readVector(kPosition, text);
        transform.values[12] = position.x;
        transform.values[13] = position.y;
        transform.values[14] = position.z;
        world.setTransform(*instance, transform);
        return true;
    }

    const core::TypeDescriptor& type = meshes->getValues();
    const core::TypeDescriptor::Property& property = debug::PropertyInspector::find(type, keys[1]);
    MeshComponent3D::Settings settings = readSettings(world, *instance);
    type.write(&settings, property, debug::PropertyInspector::read(property, text));
    applySettings(world, *instance, settings);
    return true;
}

bool WorldInspector3D::setLight(const Place& place, std::span<const std::string> keys, std::string_view text) {
    const std::optional<LightInstance3D> light = place.render && keys.size() == 2 ? findLight(*place.render, keys.front()) : std::nullopt;
    if (!light) {
        return false;
    }

    if (const nodes3d::Node3D node = lights->findNode(*place.tree, *light); node.isValid()) {
        throw std::invalid_argument(std::format("The light belongs to the node \"{}\". Set the value in the node or in its component \"{}\".", node.getPath(), lights->getName()));
    }

    LightComponent3D::Settings settings{.light = place.render->getLight(*light)};
    if (keys[1] == kPosition) {
        settings.light.position = readVector(kPosition, text);
    } else if (keys[1] == kDirection) {
        settings.light.direction = readVector(kDirection, text);
    } else if (keys[1] == kProfile) {
        throw std::invalid_argument("The profile of a light without a node cannot be edited in the inspector.");
    } else {
        const core::TypeDescriptor& type = lights->getValues();
        const core::TypeDescriptor::Property& property = debug::PropertyInspector::find(type, keys[1]);
        type.write(&settings, property, debug::PropertyInspector::read(property, text));
    }

    place.render->setLight(*light, settings.light);
    return true;
}

std::string WorldInspector3D::makeKey(const nodes::Node& node) {
    return std::format("{}#{}", makeKey(node.getName()), node.getIndex());
}

std::string WorldInspector3D::makeKey(std::string_view name) {
    std::string key(name);
    std::ranges::replace(key, '.', '_');
    return key;
}

// The index at the end of a key finds the node at once, and the whole key and the parent tell that the node is still the one that the path named.
WorldInspector3D::Reached WorldInspector3D::reach(const nodes3d::NodeTree3D& tree, std::span<const std::string> keys) {
    Reached reached{.node = {}, .rest = keys};
    while (!reached.rest.empty()) {
        const std::string_view key = reached.rest.front();
        const std::size_t mark = key.rfind('#');
        const std::optional<std::uint32_t> index = mark != std::string_view::npos ? debug::Inspector::readIndex(key.substr(mark + 1)) : std::nullopt;
        const nodes::Node node = index ? tree.getNodeAt(*index) : nodes::Node{};
        if (!node.isValid() || node.getParent() != static_cast<const nodes::Node&>(reached.node) || makeKey(node) != key) {
            break;
        }

        reached.node = nodes3d::Node3D::from(node);
        reached.rest = reached.rest.subspan(1);
    }

    return reached;
}

std::optional<nodes::Component> WorldInspector3D::findComponent(const nodes3d::Node3D& node, std::string_view key) {
    for (nodes::Component& component : node.getComponents()) {
        if (makeKey(component.getType()->getName()) == key) {
            return std::move(component);
        }
    }

    return std::nullopt;
}

std::optional<MeshInstance3D> WorldInspector3D::findInstance(const RenderWorld3D& world, std::string_view slot) {
    const std::optional<std::uint32_t> wanted = debug::Inspector::readIndex(slot);
    const RenderWorld3D::Instances instances = world.getInstances();
    if (!wanted || std::ranges::find(instances.slots, *wanted) == instances.slots.end()) {
        return std::nullopt;
    }

    return MeshInstance3D{.slot = *wanted, .generation = instances.generations[*wanted]};
}

std::optional<LightInstance3D> WorldInspector3D::findLight(const RenderWorld3D& world, std::string_view slot) {
    const std::optional<std::uint32_t> wanted = debug::Inspector::readIndex(slot);
    for (std::size_t place = 0; wanted && place < world.getLightCount(); ++place) {
        if (const LightInstance3D light = world.getLightAt(place); light.slot == *wanted) {
            return light;
        }
    }

    return std::nullopt;
}

MeshComponent3D::Settings WorldInspector3D::readSettings(const RenderWorld3D& world, MeshInstance3D instance) {
    return {.tint = world.getTint(instance), .customData = world.getCustomData(instance), .lightMapPlace = world.getLightMapPlace(instance), .layers = world.getLayers(instance), .castsShadows = world.isCastingShadows(instance), .receivesShadows = world.isReceivingShadows(instance), .shadowOnly = world.isShadowOnly(instance), .visible = world.isVisible(instance), .lodBias = world.getLodBias(instance), .lodGroupLevel = world.getMembership(instance).level, .dualQuaternions = world.hasDualQuaternions(instance)};
}

void WorldInspector3D::applySettings(RenderWorld3D& world, MeshInstance3D instance, const MeshComponent3D::Settings& settings) {
    world.setTint(instance, settings.tint);
    world.setCustomData(instance, settings.customData);
    world.setLightMapPlace(instance, settings.lightMapPlace);
    world.setLayers(instance, settings.layers);
    world.setCastsShadows(instance, settings.castsShadows);
    world.setReceivesShadows(instance, settings.receivesShadows);
    world.setShadowOnly(instance, settings.shadowOnly);
    world.setVisible(instance, settings.visible);
    world.setLodBias(instance, settings.lodBias);
    world.setDualQuaternions(instance, settings.dualQuaternions);

    LodGroups3D::Membership membership = world.getMembership(instance);
    if (membership.group.isValid() && membership.level != settings.lodGroupLevel) {
        membership.level = settings.lodGroupLevel;
        world.joinLodGroup(instance, membership);
    }
}

void WorldInspector3D::addVector(debug::Inspector::Writer& entries, std::string_view key, math::Vec3 value, std::string_view unit) {
    debug::Inspector::Entry& entry = entries.add(key, "vec3", false);
    debug::Inspector::appendTuple(entry.value, std::array{value.x, value.y, value.z});
    entry.editable = true;
    entry.metadata.unit = unit;
}

math::Vec3 WorldInspector3D::readVector(std::string_view key, std::string_view text) {
    std::array<float, 3> numbers{};
    if (!debug::Inspector::readNumbers(text, numbers)) {
        throw std::invalid_argument(std::format("The value \"{}\" takes 3 numbers apart by commas, not \"{}\".", key, text));
    }

    return {numbers[0], numbers[1], numbers[2]};
}

// A node shows its axes in the colors of the axes everywhere in the tools, with the mesh and the light that it holds.
void WorldInspector3D::markNode(DebugDraw3D& draw, const nodes3d::Node3D& node) const {
    draw.drawAxes(math::Mat4::compose(node.getWorldPosition(), node.getWorldRotation(), {1.0F, 1.0F, 1.0F}), kAxis, kMarkStyle);

    const nodes::ComponentStore& components = node.getTree().getComponents();
    const std::shared_ptr<const RenderWorld3D> world = draw.getWorld();
    if (components.has(node, *meshes)) {
        const std::optional<MeshInstance3D>& instance = MeshComponent3D::getEntry({node, meshes}).instance;
        if (instance && world->contains(*instance)) {
            DebugShapes3D::drawBounds(draw, *world, *instance, kAccent, kMarkStyle);
        }
    }

    if (components.has(node, *lights)) {
        const std::optional<LightInstance3D> light = LightComponent3D::getInstance({node, lights});
        if (light && world->containsLight(*light)) {
            DebugShapes3D::drawLight(draw, world->getLight(*light), kAccent, kMarkStyle);
        }
    }
}

} // namespace haylen::graphics3d
