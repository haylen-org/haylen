#include "3d/terrain/TileMapComponent3D.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::terrain3d {

TileMapComponent3D::TileMapComponent3D(core::TypeRegistry& types, const Services& shared) : ComponentType(types.add<Settings>()), services(shared) {}

void TileMapComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("TileMapComponent3D");
    type.defaults();
    type.field<&Settings::map>("map", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::layers>("layers", {.flags = saved});
    type.field<&Settings::castsShadows>("castsShadows", {.flags = saved});
    type.field<&Settings::visible>("visible", {.flags = saved});
    type.field<&Settings::collider>("collider", {.flags = saved});
}

TileMapComponent3D::Pool& TileMapComponent3D::poolOf(const nodes::Component& component, std::size_t& index) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    index = place.index;
    return static_cast<Pool&>(place.pool);
}

void TileMapComponent3D::setMap(const nodes::Component& component, std::shared_ptr<TileMap3D> value) {
    std::size_t index = 0;
    poolOf(component, index).setMap(index, std::move(value));
}

const TileMapComponent3D::Entry& TileMapComponent3D::getEntry(const nodes::Component& component) {
    std::size_t index = 0;
    return poolOf(component, index).at(index);
}

void TileMapComponent3D::tellReload(const std::shared_ptr<TileMap3D>& map) const {
    if (services.reloads) {
        services.reloads->emit(map);
    }
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> TileMapComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

TileMapComponent3D::Pool::Pool(const TileMapComponent3D& mapType, nodes3d::NodeTree3D& owner) : ComponentPool(mapType), services(mapType.services), tree(owner) {
    // clang-format off
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D&) {
        for (const Entry& entry : entries) {
            if (entry.map) {
                entry.map->setTransform(entry.node.getWorldMatrix());
            }
        }
    }, {.priority = nodes3d::NodeTree3D::kPartPriority});
    if (services.reloads) {
        reloaded = core::ScopedConnection(services.reloads->connect([this](const std::shared_ptr<TileMap3D>& map) {
            for (Entry& entry : entries) {
                if (entry.map) {
                    entry.file.hear(map, *entry.map);
                }
            }
        }));
    }
    // clang-format on
}

TileMapComponent3D::Pool::~Pool() {
    for (const Entry& entry : entries) {
        release(entry);
    }
}

void TileMapComponent3D::Pool::add(const nodes::Node& node) {
    Entry& entry = entries.emplace_back();
    entry.node = nodes3d::Node3D::from(node);
    entry.batches = std::make_shared<TileMapBatches3D>();
    entry.colliders = std::make_unique<TileMapColliders3D>();
}

std::shared_ptr<physics3d::PhysicsWorld3D> TileMapComponent3D::Pool::findPhysics() const {
    return services.physics != nullptr ? services.physics->findTreeWorld(tree) : nullptr;
}

// The store runs no phase for a type without components, so a map that goes takes itself out of the worlds and wakes what rested on it.
void TileMapComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    entries[index].colliders->update(findPhysics(), nullptr, false);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

void TileMapComponent3D::Pool::release(const Entry& entry) noexcept {
    if (attached && entry.batches->isInWorld(*attached)) {
        attached->removePart(*entry.batches);
    }
}

// A map that code gave stays while the path stays empty. The map of a file is a copy, so what edits it leaves the file as other components load it.
void TileMapComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    if (entry.settings.map == entry.loadedMap) {
        return;
    }

    std::shared_ptr<TileMap3D> own;
    CopiedAsset3D<TileMap3D> file;
    if (!entry.settings.map.empty()) {
        const auto loaded = services.assets.load<std::shared_ptr<TileMap3D>>("tileMap3d", entry.settings.map);
        own = std::make_shared<TileMap3D>(*loaded);
        file = services.reloads ? CopiedAsset3D<TileMap3D>(loaded, *own) : CopiedAsset3D<TileMap3D>();
    }

    take(entry, std::move(own));
    entry.file = std::move(file);
    entry.loadedMap = entry.settings.map;
}

void TileMapComponent3D::Pool::take(Entry& entry, std::shared_ptr<TileMap3D> value) {
    if (value) {
        value->setTransform(entry.node.getWorldMatrix());
    }

    entry.map = std::move(value);
    entry.batches->setMap(entry.map);
}

void TileMapComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    add(node);
    Entry& made = entries.back();
    const Entry& copied = entries[index];
    made.settings = copied.settings;
    made.loadedMap = copied.loadedMap;
    made.file = copied.file;
    take(made, copied.map ? std::make_shared<TileMap3D>(*copied.map) : nullptr);
    apply(entries.size() - 1);
}

void TileMapComponent3D::Pool::setMap(std::size_t index, std::shared_ptr<TileMap3D> value) {
    // clang-format off
    const bool held = value && std::ranges::any_of(entries, [&, this](const Entry& other) {
        return &other != &entries[index] && other.map == value;
    });
    // clang-format on
    if (held) {
        throw std::invalid_argument("Another \"tileMap3d\" component holds this map. Give each component a map of its own, since it lies at the place of its node.");
    }

    Entry& entry = entries[index];
    take(entry, std::move(value));
    entry.file = {};
    entry.settings.map.clear();
    entry.loadedMap.clear();
}

void TileMapComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    std::shared_ptr<graphics3d::RenderWorld3D> world = services.graphics.findTreeWorld(tree);
    if (world != attached) {
        for (const Entry& entry : entries) {
            release(entry);
        }

        attached = std::move(world);
    }

    const std::shared_ptr<physics3d::PhysicsWorld3D> bodies = findPhysics();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        const Settings& settings = entry.settings;
        const bool active = batch.active[index] != 0;
        if (entry.map) {
            entry.map->setTransform(entry.node.getWorldMatrix());
        }

        entry.batches->setLook({.layers = settings.layers, .castsShadows = settings.castsShadows, .visible = settings.visible && entry.node.isWorldVisible()});
        entry.batches->setClipGroup(services.graphics.findClipGroup(entry.node));
        if (attached && active && !entry.batches->isInWorld()) {
            attached->addPart(entry.batches);
        }
        if (!active) {
            release(entry);
        }

        entry.colliders->update(bodies, settings.collider ? entry.map : nullptr, active);
    }
}

} // namespace haylen::terrain3d
