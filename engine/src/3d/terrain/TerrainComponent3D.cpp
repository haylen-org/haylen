#include "3d/terrain/TerrainComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::terrain3d {

TerrainComponent3D::TerrainComponent3D(core::TypeRegistry& types, const Services& shared) : ComponentType(types.add<Settings>()), services(shared) {}

void TerrainComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags asset{.serialize = true, .inspect = true, .asset = true};
    type.name("TerrainComponent3D");
    type.defaults();
    type.field<&Settings::terrain>("terrain", {.flags = asset});
    type.field<&Settings::material>("material", {.flags = asset});
    type.field<&Settings::lodDistance>("lodDistance", {.flags = saved});
    type.field<&Settings::layers>("layers", {.flags = saved});
    type.field<&Settings::castsShadows>("castsShadows", {.flags = saved});
    type.field<&Settings::visible>("visible", {.flags = saved});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::blendDepth>("blendDepth", {.flags = saved});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::slopeStart>("slopeStart", {.flags = saved, .unit = "radians"});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::slopeFinish>("slopeFinish", {.flags = saved, .unit = "radians"});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::farStart>("farStart", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::farFinish>("farFinish", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::farScale>("farScale", {.flags = saved});
    type.nested<&Settings::surface, &TerrainSurface3D::Options::stochasticCell>("stochasticCell", {.flags = saved, .unit = "meters"});
    type.field<&Settings::layerTiles>("layerTiles", {.flags = saved, .unit = "meters"});
    type.field<&Settings::layerRoughness>("layerRoughness", {.flags = saved});
    type.field<&Settings::layerMetallic>("layerMetallic", {.flags = saved});
    type.field<&Settings::layerNormalStrength>("layerNormalStrength", {.flags = saved});
    type.field<&Settings::collider>("collider", {.flags = saved});
    type.field<&Settings::friction>("friction", {.flags = saved});
    type.field<&Settings::restitution>("restitution", {.flags = saved});
}

TerrainSurface3D::Options TerrainComponent3D::makeSurface(const Settings& settings) {
    using Layer = TerrainSurface3D::Layer;
    const std::array<std::pair<const std::vector<float>*, float Layer::*>, 4> lists{{{&settings.layerTiles, &Layer::tile}, {&settings.layerRoughness, &Layer::roughness}, {&settings.layerMetallic, &Layer::metallic}, {&settings.layerNormalStrength, &Layer::normalStrength}}};
    TerrainSurface3D::Options surface = settings.surface;
    for (const auto& [values, member] : lists) {
        surface.layers.resize(std::max(surface.layers.size(), values->size()));
        for (std::size_t layer = 0; layer < values->size(); ++layer) {
            surface.layers[layer].*member = (*values)[layer];
        }
    }

    return TerrainSurface3D(std::move(surface)).getOptions();
}

void TerrainComponent3D::check(const Settings& settings, bool collides) {
    if (!(settings.lodDistance > 0.0F) || !std::isfinite(settings.lodDistance)) {
        throw std::invalid_argument("The property \"lodDistance\" of the \"terrain3d\" component must be a finite number above zero.");
    }
    if (!(settings.friction >= 0.0F) || !std::isfinite(settings.friction) || !(settings.restitution >= 0.0F) || !std::isfinite(settings.restitution)) {
        throw std::invalid_argument("The properties \"friction\" and \"restitution\" of the \"terrain3d\" component must be finite numbers from 0 on.");
    }
    static_cast<void>(makeSurface(settings));
    if (settings.collider && !collides) {
        throw std::invalid_argument("The property \"collider\" of the \"terrain3d\" component needs 3D physics, which this app leaves out. Take \"haylen.physics3d\" off the list \"engine.remove\" of \"haylen.json\", or set \"collider\" to false.");
    }
}

TerrainComponent3D::Pool& TerrainComponent3D::poolOf(const nodes::Component& component, std::size_t& index) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    index = place.index;
    return static_cast<Pool&>(place.pool);
}

void TerrainComponent3D::setSource(const nodes::Component& component, TerrainSource3D value) {
    std::size_t index = 0;
    poolOf(component, index).setSource(index, std::move(value));
}

void TerrainComponent3D::setMaterial(const nodes::Component& component, graphics3d::Material3D value) {
    std::size_t index = 0;
    poolOf(component, index).setMaterial(index, std::move(value));
}

const TerrainComponent3D::Entry& TerrainComponent3D::getEntry(const nodes::Component& component) {
    std::size_t index = 0;
    return poolOf(component, index).at(index);
}

void TerrainComponent3D::tellReload(const std::shared_ptr<Terrain3D>& terrain) const {
    if (services.reloads) {
        services.reloads->emit(terrain);
    }
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> TerrainComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

TerrainComponent3D::Pool::Pool(const TerrainComponent3D& terrainType, nodes3d::NodeTree3D& owner) : ComponentPool(terrainType), services(terrainType.services), tree(owner) {
    // clang-format off
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D&) {
        for (Entry& entry : entries) {
            entry.source.setPosition(entry.node.getWorldPosition());
        }
    }, {.priority = nodes3d::NodeTree3D::kPartPriority});
    if (services.reloads) {
        reloaded = core::ScopedConnection(services.reloads->connect([this](const std::shared_ptr<Terrain3D>& terrain) {
            for (Entry& entry : entries) {
                if (const std::shared_ptr<Terrain3D>& own = entry.source.getTerrain()) {
                    entry.file.hear(terrain, *own);
                }
            }
        }));
    }
    // clang-format on
}

TerrainComponent3D::Pool::~Pool() {
    for (const Entry& entry : entries) {
        release(entry);
    }
}

graphics3d::Material3D TerrainComponent3D::Pool::makeGround() {
    return graphics3d::Material3D::create({.clipCap = graphics3d::Material3D::ClipCap{}});
}

void TerrainComponent3D::Pool::add(const nodes::Node& node) {
    Entry& entry = entries.emplace_back();
    entry.node = nodes3d::Node3D::from(node);
    entry.material = makeGround();
    entry.chunks = std::make_shared<TerrainChunks3D>(services.drawing);
    if (services.physics != nullptr) {
        entry.ground = std::make_unique<TerrainGround3D>(*services.physics);
    }

    refreshLook(entry);
}

// The store runs no phase for a type without components, so a terrain that goes takes itself out of the worlds.
void TerrainComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void TerrainComponent3D::Pool::release(const Entry& entry) noexcept {
    if (attached && entry.chunks->isInWorld(*attached)) {
        attached->removePart(*entry.chunks);
    }
}

// A ground or a material that code gave stays while its path stays empty. The terrain of a file is a copy, so what edits it leaves the file as other components load it.
void TerrainComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const Settings& settings = entry.settings;
    check(settings, services.physics != nullptr);
    if (settings.terrain != entry.loadedTerrain) {
        TerrainSource3D own;
        CopiedAsset3D<Terrain3D> file;
        if (!settings.terrain.empty()) {
            const auto loaded = services.assets.load<std::shared_ptr<Terrain3D>>("terrain3d", settings.terrain);
            const auto copied = std::make_shared<Terrain3D>(*loaded);
            own = TerrainSource3D(copied);
            file = services.reloads ? CopiedAsset3D<Terrain3D>(loaded, *copied) : CopiedAsset3D<Terrain3D>();
        }

        take(entry, std::move(own));
        entry.file = std::move(file);
        entry.loadedTerrain = settings.terrain;
    }
    if (settings.material != entry.loadedMaterial) {
        entry.material = settings.material.empty() ? makeGround() : services.assets.load<graphics3d::Material3D>("material3d", settings.material);
        entry.loadedMaterial = settings.material;
    }

    refreshLook(entry);
    if (entry.ground) {
        entry.ground->setMaterial(settings.friction, settings.restitution);
    }
}

void TerrainComponent3D::Pool::refreshLook(Entry& entry) const {
    const Settings& settings = entry.settings;
    entry.chunks->setLook({.lodDistance = settings.lodDistance, .layers = settings.layers, .castsShadows = settings.castsShadows, .visible = settings.visible && entry.node.isWorldVisible(), .material = entry.material, .surface = makeSurface(settings)});
}

void TerrainComponent3D::Pool::take(Entry& entry, TerrainSource3D value) {
    entry.source = std::move(value);
    entry.source.setPosition(entry.node.getWorldPosition());
    entry.chunks->setSource(entry.source);
}

void TerrainComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    add(node);
    Entry& made = entries.back();
    const Entry& copied = entries[index];
    made.settings = copied.settings;
    made.loadedTerrain = copied.loadedTerrain;
    made.loadedMaterial = copied.loadedMaterial;
    made.file = copied.file;
    made.material = copied.material;
    take(made, copied.source.clone());
    apply(entries.size() - 1);
}

void TerrainComponent3D::Pool::setSource(std::size_t index, TerrainSource3D value) {
    // clang-format off
    const bool held = std::ranges::any_of(entries, [&, this](const Entry& other) {
        return &other != &entries[index] && !value.isEmpty() && other.source == value;
    });
    // clang-format on
    if (held) {
        throw std::invalid_argument("Another \"terrain3d\" component holds this terrain. Give each component a terrain of its own, since it lies at the place of its node.");
    }

    Entry& entry = entries[index];
    take(entry, std::move(value));
    entry.file = {};
    entry.settings.terrain.clear();
    entry.loadedTerrain.clear();
}

void TerrainComponent3D::Pool::setMaterial(std::size_t index, graphics3d::Material3D value) {
    Entry& entry = entries[index];
    entry.material = std::move(value);
    entry.settings.material.clear();
    entry.loadedMaterial.clear();
    refreshLook(entry);
}

void TerrainComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    std::shared_ptr<graphics3d::RenderWorld3D> world = services.graphics.findTreeWorld(tree);
    if (world != attached) {
        for (const Entry& entry : entries) {
            release(entry);
        }

        attached = std::move(world);
    }

    const std::shared_ptr<physics3d::PhysicsWorld3D> bodies = services.physics != nullptr ? services.physics->findTreeWorld(tree) : nullptr;
    for (std::size_t index = 0; index < entries.size(); ++index) {
        Entry& entry = entries[index];
        const bool active = batch.active[index] != 0;
        entry.source.setPosition(entry.node.getWorldPosition());
        entry.chunks->beginFrame();
        entry.chunks->setVisible(entry.settings.visible && entry.node.isWorldVisible());
        entry.chunks->setClipGroup(services.graphics.findClipGroup(entry.node));
        if (attached && active && !entry.chunks->isInWorld()) {
            attached->addPart(entry.chunks);
        }
        if (!active) {
            release(entry);
        }

        if (entry.ground && entry.settings.collider) {
            entry.ground->update(bodies, entry.source, active);
        } else if (entry.ground) {
            entry.ground->clear();
        }
    }
}

bool TerrainComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (active[index] != 0 && (entries[index].chunks->isBuilding() || (entries[index].ground && entries[index].ground->isBuilding()))) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::terrain3d
