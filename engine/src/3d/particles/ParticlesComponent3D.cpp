#include "3d/particles/ParticlesComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::particles3d {

ParticlesComponent3D::ParticlesComponent3D(core::TypeRegistry& types, Services shared) : ComponentType(types.add<Settings>()), services(std::move(shared)) {}

void ParticlesComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("ParticlesComponent3D");
    type.defaults();
    type.field<&Settings::effect>("effect", {.flags = {.serialize = true, .inspect = true, .asset = true}});
}

ParticlesComponent3D::Pool& ParticlesComponent3D::poolOf(const nodes::Component& component, std::size_t& index) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    index = place.index;
    return static_cast<Pool&>(place.pool);
}

void ParticlesComponent3D::setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect3D> value) {
    if (!value) {
        throw std::invalid_argument("A particles component needs an effect.");
    }

    std::size_t index = 0;
    poolOf(component, index).setEffect(index, std::move(value));
}

void ParticlesComponent3D::setEmitter(const nodes::Component& component, const EmitterConfig3D& value) {
    std::size_t index = 0;
    poolOf(component, index).setEmitter(index, value);
}

const ParticlesComponent3D::Entry& ParticlesComponent3D::getEntry(const nodes::Component& component) {
    std::size_t index = 0;
    return poolOf(component, index).placeAtNode(index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> ParticlesComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

ParticlesComponent3D::Pool::Pool(const ParticlesComponent3D& particlesType, nodes3d::NodeTree3D& owner) : ComponentPool(particlesType), services(particlesType.services), tree(owner) {
    // clang-format off
    shifted = tree.originShifted.connect([this](const nodes3d::OriginShift3D& shift) {
        for (const Entry& entry : entries) {
            const std::shared_ptr<graphics3d::RenderWorld3D::Part> part = getPart(entry);
            if (part && !part->isInWorld()) {
                part->shiftOrigin(shift.offset);
            }
        }
    }, {.priority = nodes3d::NodeTree3D::kPartPriority});
    // clang-format on
}

ParticlesComponent3D::Pool::~Pool() {
    releaseAll();
}

void ParticlesComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
}

// The store runs no phase for a type without components, so particles that go take themselves out of the world.
void ParticlesComponent3D::Pool::remove(std::size_t index) {
    release(entries[index]);
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

std::shared_ptr<graphics3d::RenderWorld3D::Part> ParticlesComponent3D::Pool::getPart(const Entry& entry) {
    if (entry.system) {
        return entry.system;
    }

    return entry.emitter;
}

void ParticlesComponent3D::Pool::release(const Entry& entry) noexcept {
    const std::shared_ptr<graphics3d::RenderWorld3D::Part> part = getPart(entry);
    if (part && attached && part->isInWorld(*attached)) {
        attached->removePart(*part);
    }
}

void ParticlesComponent3D::Pool::releaseAll() noexcept {
    for (const Entry& entry : entries) {
        release(entry);
    }
}

template <typename Visit> void ParticlesComponent3D::Pool::forEachEmitter(const Entry& entry, Visit&& visit) {
    if (entry.emitter) {
        visit(*entry.emitter);
    }

    if (entry.system) {
        for (std::size_t index = 0; index < entry.system->getEmitterCount(); ++index) {
            visit(*entry.system->getEmitter(index));
        }
    }
}

void ParticlesComponent3D::Pool::keepSurfaces(Entry& entry) {
    if (!entry.system && !entry.emitter) {
        return;
    }

    entry.surfaces.clear();
    forEachEmitter(entry, [&entry](const ParticleEmitter3D& emitter) { entry.surfaces.push_back({.mask = emitter.getCollisionMask(), .heights = emitter.getCollisionHeights(), .field = emitter.getCollisionField(), .vectors = emitter.getVectorField()}); });
}

// Each emitter takes the surfaces of the one that played in its place, and an emitter past them those of the last one.
void ParticlesComponent3D::Pool::play(Entry& entry, std::shared_ptr<ParticleSystem3D> system, std::shared_ptr<ParticleEmitter3D> emitter) {
    keepSurfaces(entry);
    release(entry);
    entry.system = std::move(system);
    entry.emitter = std::move(emitter);

    std::size_t place = 0;
    // clang-format off
    forEachEmitter(entry, [this, &entry, &place](ParticleEmitter3D& next) {
        const Surfaces surfaces = entry.surfaces.empty() ? Surfaces{} : entry.surfaces[std::min(place++, entry.surfaces.size() - 1)];
        next.setCollisionWorld(bodies, surfaces.mask);
        next.setCollisionHeights(surfaces.heights);
        next.setCollisionField(surfaces.field);
        next.setVectorField(surfaces.vectors);
    });
    // clang-format on
}

// Particles made in code stay while the path of the effect stays empty.
void ParticlesComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const std::string& path = entry.settings.effect;
    if (path == entry.loaded) {
        return;
    }

    if (path.empty()) {
        play(entry, nullptr, nullptr);
        entry.effect.reset();
        entry.loaded.clear();
        return;
    }

    std::shared_ptr<const ParticleEffect3D> effect = services.assets.load<std::shared_ptr<ParticleEffect3D>>("particles3d", path);
    play(entry, std::make_shared<ParticleSystem3D>(*effect, made++, services.kit), nullptr);
    entry.effect = std::move(effect);
    entry.loaded = path;
}

// A clone plays particles of its own, made from the effect or the settings of the emitter of its source.
void ParticlesComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    keepSurfaces(entries[index]);
    Entry copied{.node = nodes3d::Node3D::from(node), .settings = entries[index].settings, .loaded = entries[index].loaded, .effect = entries[index].effect, .surfaces = entries[index].surfaces};
    if (copied.effect) {
        play(copied, std::make_shared<ParticleSystem3D>(*copied.effect, made++, services.kit), nullptr);
    } else if (const std::shared_ptr<ParticleEmitter3D>& emitter = entries[index].emitter) {
        play(copied, nullptr, std::make_shared<ParticleEmitter3D>(emitter->getConfig(), made++, services.kit));
    }

    entries.push_back(std::move(copied));
}

void ParticlesComponent3D::Pool::setEffect(std::size_t index, std::shared_ptr<const ParticleEffect3D> value) {
    Entry& entry = entries[index];
    play(entry, std::make_shared<ParticleSystem3D>(*value, made++, services.kit), nullptr);
    entry.effect = std::move(value);
    entry.settings.effect.clear();
    entry.loaded.clear();
}

void ParticlesComponent3D::Pool::setEmitter(std::size_t index, const EmitterConfig3D& value) {
    Entry& entry = entries[index];
    play(entry, nullptr, std::make_shared<ParticleEmitter3D>(value, made++, services.kit));
    entry.effect.reset();
    entry.settings.effect.clear();
    entry.loaded.clear();
}

void ParticlesComponent3D::Pool::follow() {
    std::shared_ptr<graphics3d::RenderWorld3D> world = services.graphics.findTreeWorld(tree);
    if (world != attached) {
        releaseAll();
        attached = std::move(world);
    }

    std::shared_ptr<physics3d::PhysicsWorld3D> found = services.physics.findTreeWorld(tree);
    if (found == bodies) {
        return;
    }

    bodies = std::move(found);
    for (const Entry& entry : entries) {
        forEachEmitter(entry, [this](ParticleEmitter3D& emitter) { emitter.setCollisionWorld(bodies, emitter.getCollisionMask()); });
    }
}

// Particles have one scale, so a node with a scale of its own on each axis gives them the one that keeps its volume.
template <typename Particles> void ParticlesComponent3D::Pool::place(Particles& particles, const nodes3d::Node3D& node, bool rested) {
    const math::Vec3 scale = node.getWorldScale();
    particles.setPosition(node.getWorldPosition());
    particles.setRotation(node.getWorldRotation());
    particles.setScale(std::cbrt(std::fabs(scale.x * scale.y * scale.z)));

    if (rested) {
        particles.hold();
    }
}

const ParticlesComponent3D::Entry& ParticlesComponent3D::Pool::placeAtNode(std::size_t index) {
    const Entry& entry = entries[index];
    if (entry.system) {
        place(*entry.system, entry.node, false);
    } else if (entry.emitter) {
        place(*entry.emitter, entry.node, false);
    }

    return entry;
}

// The tree placed its nodes before this phase, so particles are born where their nodes moved this frame. A listener of an observer may change the components of the tree, so every set of particles has its place before the first one advances, and they advance from a list of their own.
void ParticlesComponent3D::Pool::run(nodes::Phase, const Batch& batch) {
    follow();
    playing.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        Entry& entry = entries[index];
        const std::shared_ptr<graphics3d::RenderWorld3D::Part> part = getPart(entry);
        if (!part) {
            continue;
        }

        if (batch.active[index] == 0) {
            release(entry);
            entry.rested = true;
            continue;
        }

        part->setClipGroup(services.graphics.findClipGroup(entry.node));
        if (attached && !part->isInWorld()) {
            attached->addPart(part);
        }

        const bool rested = std::exchange(entry.rested, false);
        if (entry.system) {
            place(*entry.system, entry.node, rested);
        } else {
            place(*entry.emitter, entry.node, rested);
        }

        playing.push_back({.system = entry.system, .emitter = entry.emitter});
    }

    for (const Playing& particles : playing) {
        if (particles.system) {
            particles.system->update(batch.deltaSeconds, services.jobs);
        } else {
            particles.emitter->update(batch.deltaSeconds, services.jobs);
        }
    }

    playing.clear();
}

bool ParticlesComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        if (active[index] != 0 && ((entry.system && entry.system->isAlive()) || (entry.emitter && entry.emitter->isAlive()))) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::particles3d
