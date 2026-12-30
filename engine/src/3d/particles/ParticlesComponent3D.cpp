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
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::particles3d {

ParticlesComponent3D::ParticlesComponent3D(core::TypeRegistry& types, Services shared) : ComponentType(types.add<Settings>()), services(std::move(shared)) {}

void ParticlesComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("ParticlesComponent3D");
    type.defaults();
    type.field<&Settings::effect>("effect", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::pauseOffscreen>("pauseOffscreen", {.flags = {.serialize = true, .inspect = true}});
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

ParticlesComponent3D::Pool::Pool(const ParticlesComponent3D& particlesType, nodes3d::NodeTree3D& owner) : ComponentPool(particlesType), services(particlesType.services), tree(owner), sight(std::make_shared<Sight>(*this)) {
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
    if (attached) {
        attached->removePart(*sight);
    }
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
    entry.pause.wake();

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
        if (attached) {
            attached->removePart(*sight);
        }

        attached = std::move(world);
        if (attached) {
            attached->addPart(sight);
        }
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

float ParticlesComponent3D::Pool::getScale(const nodes3d::Node3D& node) {
    const math::Vec3 scale = node.getWorldScale();
    return std::cbrt(std::fabs(scale.x * scale.y * scale.z));
}

void ParticlesComponent3D::Pool::reshape(Entry& entry) {
    const math::Quat rotation = entry.node.getWorldRotation();
    const float scale = getScale(entry.node);
    const bool turned = std::fabs(math::Quat::dot(rotation, entry.rotation)) < kSameTurn && !(entry.system ? entry.system->isSameTurned() : entry.emitter->isSameTurned());
    if (!turned && std::fabs(scale - entry.scale) <= entry.scale * kScaleTolerance) {
        return;
    }

    entry.rotation = rotation;
    entry.scale = scale;
    entry.pause.wake();
}

template <typename Particles> void ParticlesComponent3D::Pool::place(Particles& particles, const nodes3d::Node3D& node, Arrival arrival) {
    particles.setPosition(node.getWorldPosition());
    particles.setRotation(node.getWorldRotation());
    particles.setScale(getScale(node));

    if (arrival == Arrival::Unseen) {
        particles.carry();
    } else if (arrival == Arrival::Rested) {
        particles.hold();
    }
}

void ParticlesComponent3D::Pool::place(const Entry& entry, Arrival arrival) {
    if (entry.system) {
        place(*entry.system, entry.node, arrival);
    } else if (entry.emitter) {
        place(*entry.emitter, entry.node, arrival);
    }
}

void ParticlesComponent3D::Pool::Sight::prepare(graphics3d::RenderWorld3D&) {}

void ParticlesComponent3D::Pool::Sight::leave(graphics3d::RenderWorld3D&) noexcept {}

void ParticlesComponent3D::Pool::Sight::see(const graphics3d::RenderWorld3D::View& view) {
    if (!view.hidden) {
        pool.see(view);
    }
}

// A box near a corner of the view may count as seen though it lies outside, as in the culling of the meshes.
void ParticlesComponent3D::Pool::see(const graphics3d::RenderWorld3D::View& view) {
    const math::Rect2D area = view.camera.getViewArea(view.destination);
    if (entries.empty() || !(area.width > 0.0F && area.height > 0.0F)) {
        return;
    }

    const math::Frustum3D frustum = view.camera.getFrustum(area, view.destination);
    for (Entry& entry : entries) {
        const std::optional<math::Box3D> box = getPart(entry) ? getBox(entry) : std::nullopt;
        if (!box || frustum.classify(*box) == math::Frustum3D::Containment::Outside) {
            continue;
        }

        entry.pause.see();
        if (entry.pause.isPaused()) {
            place(entry, Arrival::Unseen);
        }
    }
}

// Paused particles come along with their node, so their room stands there, with half of its size more around it, where they go on before a view shows them.
std::optional<math::Box3D> ParticlesComponent3D::Pool::getBox(const Entry& entry) {
    if (!entry.pause.isPaused()) {
        return entry.shown;
    }

    const math::Box3D room = entry.pause.getRoom().value_or(math::Box3D{});
    const math::Vec3 size = room.getSize();
    const math::Vec3 at = entry.node.getWorldPosition();
    return math::Box3D{room.min + at, room.max + at}.expanded(std::max({size.x, size.y, size.z, kLeastRoom}) * 0.5F);
}

void ParticlesComponent3D::Pool::measure(Entry& entry) {
    entry.shown = entry.system ? entry.system->getShownBox() : entry.emitter->getShownBox();
    if (entry.shown && entry.pause.isSettling()) {
        const math::Vec3 at = entry.system ? entry.system->getPosition() : entry.emitter->getPosition();
        entry.pause.take({entry.shown->min - at, entry.shown->max - at});
    }
}

const ParticlesComponent3D::Entry& ParticlesComponent3D::Pool::placeAtNode(std::size_t index) {
    const Entry& entry = entries[index];
    place(entry, entry.pause.isPaused() ? Arrival::Unseen : Arrival::Moving);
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

        // Particles that end by themselves run to their end wherever they are, so none of them waits for a view to show the rest of its life.
        const bool unseen = entry.pause.isPaused();
        reshape(entry);
        const bool endless = entry.system ? entry.system->isEndless() : entry.emitter->isEndless();
        const float settle = entry.system ? entry.system->getSettleSeconds() : entry.emitter->getSettleSeconds();
        const std::uint64_t changes = entry.system ? entry.system->getChanges() : entry.emitter->getChanges();
        if (!entry.pause.advance(batch.deltaSeconds, entry.settings.pauseOffscreen && endless, settle, changes)) {
            continue;
        }

        const bool rested = std::exchange(entry.rested, false);
        place(entry, unseen ? Arrival::Unseen : (rested ? Arrival::Rested : Arrival::Moving));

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
    for (Entry& entry : entries) {
        if (entry.settings.pauseOffscreen && !entry.pause.isPaused() && getPart(entry)) {
            measure(entry);
        }
    }
}

bool ParticlesComponent3D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        if (active[index] != 0 && !entry.pause.isPaused() && ((entry.system && entry.system->isAlive()) || (entry.emitter && entry.emitter->isAlive()))) {
            return true;
        }
    }

    return false;
}

} // namespace haylen::particles3d
