#include "2d/particles/ParticlesComponent2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/nodes/ComponentStore.hpp"

namespace haylen::particles2d {

ParticlesComponent2D::ParticlesComponent2D(core::TypeRegistry& types, assets::Manager& manager, core::JobSystem& workers, std::shared_ptr<GpuSimulation2D> simulation) : ComponentType(types.add<Settings>()), assets(manager), jobs(workers), gpu(std::move(simulation)) {}

void ParticlesComponent2D::Settings::describe(core::TypeBuilder<Settings>& type) {
    type.name("ParticlesComponent2D");
    type.defaults();
    type.field<&Settings::effect>("effect", {.flags = {.serialize = true, .inspect = true, .asset = true}});
    type.field<&Settings::pauseOffscreen>("pauseOffscreen", {.flags = {.serialize = true, .inspect = true}});
}

ParticlesComponent2D::Pool& ParticlesComponent2D::poolOf(const nodes::Component& component, std::size_t& index) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    index = place.index;
    return static_cast<Pool&>(place.pool);
}

void ParticlesComponent2D::setEffect(const nodes::Component& component, std::shared_ptr<const ParticleEffect2D> value) {
    if (!value) {
        throw std::invalid_argument("A particles component needs an effect.");
    }

    std::size_t index = 0;
    poolOf(component, index).setEffect(index, std::move(value));
}

void ParticlesComponent2D::setEmitter(const nodes::Component& component, const EmitterConfig2D& value) {
    std::size_t index = 0;
    poolOf(component, index).setEmitter(index, value);
}

const ParticlesComponent2D::Entry& ParticlesComponent2D::getEntry(const nodes::Component& component) {
    std::size_t index = 0;
    return poolOf(component, index).placeAtNode(index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 2D alone.
std::unique_ptr<nodes::ComponentPool> ParticlesComponent2D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes2d::NodeTree2D&>(tree), assets, jobs, gpu);
}

ParticlesComponent2D::Pool::Pool(const ParticlesComponent2D& particlesType, nodes2d::NodeTree2D& owner, assets::Manager& manager, core::JobSystem& workers, std::shared_ptr<GpuSimulation2D> simulation) : DrawablePool2D(particlesType), tree(owner), assets(manager), jobs(workers), gpu(std::move(simulation)) {}

void ParticlesComponent2D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes2d::Node2D::from(node)});
}

void ParticlesComponent2D::Pool::remove(std::size_t index) {
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
    }

    entries.pop_back();
}

// Particles made in code stay while the path of the effect stays empty.
void ParticlesComponent2D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const std::string& path = entry.settings.effect;
    if (path == entry.loaded) {
        return;
    }

    entry.pause.wake();
    if (path.empty()) {
        entry.effect.reset();
        entry.system.reset();
        entry.emitter.reset();
        entry.loaded.clear();
        return;
    }

    std::shared_ptr<const ParticleEffect2D> effect = assets.load<std::shared_ptr<ParticleEffect2D>>("particles2d", path);
    entry.system = std::make_shared<ParticleSystem2D>(*effect, made++, gpu);
    entry.effect = std::move(effect);
    entry.emitter.reset();
    entry.loaded = path;
}

// A clone plays particles of its own, made from the effect or the settings of the emitter of its source.
void ParticlesComponent2D::Pool::copy(std::size_t index, const nodes::Node& node) {
    Entry copied{.node = nodes2d::Node2D::from(node), .settings = entries[index].settings, .loaded = entries[index].loaded, .effect = entries[index].effect};
    if (copied.effect) {
        copied.system = std::make_shared<ParticleSystem2D>(*copied.effect, made++, gpu);
    }

    if (const std::shared_ptr<ParticleEmitter2D>& emitter = entries[index].emitter) {
        copied.emitter = std::make_shared<ParticleEmitter2D>(emitter->getConfig(), made++, gpu);
    }

    entries.push_back(std::move(copied));
}

void ParticlesComponent2D::Pool::setEffect(std::size_t index, std::shared_ptr<const ParticleEffect2D> value) {
    Entry& entry = entries[index];
    entry.system = std::make_shared<ParticleSystem2D>(*value, made++, gpu);
    entry.pause.wake();
    entry.effect = std::move(value);
    entry.emitter.reset();
    entry.settings.effect.clear();
    entry.loaded.clear();
}

void ParticlesComponent2D::Pool::setEmitter(std::size_t index, const EmitterConfig2D& value) {
    Entry& entry = entries[index];
    entry.emitter = std::make_shared<ParticleEmitter2D>(value, made++, gpu);
    entry.pause.wake();
    entry.effect.reset();
    entry.system.reset();
    entry.settings.effect.clear();
    entry.loaded.clear();
}

void ParticlesComponent2D::Pool::place(const Entry& entry, const math::Transform2D& world, Arrival arrival) {
    const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world);
    const float scale = std::sqrt(std::fabs(world.getDeterminant()));

    // The placement keeps a mirror on its height, and an emitter swaps left and right, which is the same mirror half a turn further.
    const bool mirrored = placement.scale.y < 0.0F;
    const float rotation = mirrored ? math::Math::wrapAngle(placement.rotation + math::Math::kPi) : placement.rotation;
    // clang-format off
    const auto turnFrom = [&](float before, bool wasMirrored) {
        return mirrored == wasMirrored ? rotation - before : 0.0F;
    };
    // clang-format on
    if (entry.system) {
        const float turn = turnFrom(entry.system->getRotation(), entry.system->isMirrored());
        entry.system->setPosition(placement.position);
        entry.system->setRotation(rotation);
        entry.system->setMirrored(mirrored);
        entry.system->setScale(scale);
        if (arrival == Arrival::Unseen) {
            entry.system->carry(turn);
        } else if (arrival == Arrival::Rested) {
            entry.system->hold();
        }
    } else if (entry.emitter) {
        const float turn = turnFrom(entry.emitter->rotation, entry.emitter->mirrored);
        entry.emitter->position = placement.position;
        entry.emitter->rotation = rotation;
        entry.emitter->mirrored = mirrored;
        entry.emitter->scale = scale;
        if (arrival == Arrival::Unseen) {
            entry.emitter->carry(turn);
        } else if (arrival == Arrival::Rested) {
            entry.emitter->hold();
        }
    }
}

const ParticlesComponent2D::Entry& ParticlesComponent2D::Pool::placeAtNode(std::size_t index) {
    const Entry& entry = entries[index];
    if (entry.system || entry.emitter) {
        place(entry, entry.node.getWorldTransform(), entry.pause.isPaused() ? Arrival::Unseen : Arrival::Moving);
    }

    return entry;
}

// The tree placed its nodes before this phase, so particles are born where their nodes moved this frame. A module of a plugin may change the components of the tree, so every set of particles has its place before the first one advances, and they advance from a list of their own.
void ParticlesComponent2D::Pool::run(nodes::Phase, const Batch& batch) {
    playing.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        Entry& entry = entries[index];
        if (batch.active[index] == 0) {
            entry.rested = true;
            continue;
        }

        const bool unseen = entry.pause.isPaused();
        const math::Transform2D& world = tree.getWorldState(batch.nodes[index].getIndex()).transform;
        reshape(entry, {world.applyVector({1.0F, 0.0F}), world.applyVector({0.0F, 1.0F})}, batch.deltaSeconds);

        if (!advancePause(entry, batch.deltaSeconds)) {
            continue;
        }

        const bool rested = std::exchange(entry.rested, false);
        place(entry, world, unseen ? Arrival::Unseen : (rested ? Arrival::Rested : Arrival::Moving));
        playing.push_back({.system = entry.system, .emitter = entry.emitter});
    }

    for (const Playing& particles : playing) {
        if (particles.system) {
            particles.system->update(batch.deltaSeconds, jobs);
        } else if (particles.emitter) {
            particles.emitter->update(batch.deltaSeconds, jobs);
        }
    }

    playing.clear();
    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (batch.active[index] != 0 && entries[index].pause.isSettling()) {
            measureRoom(entries[index]);
        }
    }
}

// A node that only moves takes the room of its particles along. One that turns on at the speed at which they settled keeps it for particles that look the same turned, and takes it along in every direction for those that turn as a whole. Any other change gives the particles a new room, and so does a new speed, since the plume of a node that turns is another one than that of a node that stands still.
void ParticlesComponent2D::Pool::reshape(Entry& entry, const std::array<math::Vec2, 2>& sides, float deltaSeconds) noexcept {
    if ((sides == entry.sides && entry.spin == 0.0F) || deltaSeconds <= 0.0F) {
        return;
    }

    const float angle = sides[0].getAngle();
    const float spin = math::Math::wrapAngle(angle - entry.angle) / deltaSeconds;
    entry.angle = angle;

    const float most = std::max(std::max(std::fabs(spin), std::fabs(entry.spin)) * kSpinTolerance, kLeastSpin);
    if (std::fabs(spin - entry.spin) <= most && isTurn(entry.sides, sides)) {
        if (entry.system ? entry.system->isSameTurned() : entry.emitter && entry.emitter->isSameTurned()) {
            return;
        }

        if (entry.system ? entry.system->turnsWhole() : entry.emitter && entry.emitter->turnsWhole()) {
            entry.pause.turn();
            return;
        }
    }

    entry.sides = sides;
    entry.spin = spin;
    entry.pause.wake();
}

// A turn keeps the lengths of the sides, the angle between them and the hand they stand in.
bool ParticlesComponent2D::Pool::isTurn(const std::array<math::Vec2, 2>& from, const std::array<math::Vec2, 2>& to) noexcept {
    const float across = from[0].getLengthSquared();
    const float down = from[1].getLengthSquared();
    const float most = std::max(across, down) * kTurnTolerance;
    // clang-format off
    const auto isSame = [most](float before, float after) {
        return std::fabs(before - after) <= most;
    };
    // clang-format on
    return isSame(across, to[0].getLengthSquared()) && isSame(down, to[1].getLengthSquared()) && isSame(math::Vec2::dot(from[0], from[1]), math::Vec2::dot(to[0], to[1])) && isSame(math::Vec2::cross(from[0], from[1]), math::Vec2::cross(to[0], to[1]));
}

// Particles that end by themselves run to their end wherever they are, so none of them waits for a view to show the rest of its life.
bool ParticlesComponent2D::Pool::advancePause(Entry& entry, float deltaSeconds) noexcept {
    const bool pauses = entry.settings.pauseOffscreen;
    if (entry.system) {
        return entry.pause.advance(deltaSeconds, pauses && entry.system->isEndless(), entry.system->getSettleSeconds(), entry.system->getChanges());
    }

    if (entry.emitter) {
        return entry.pause.advance(deltaSeconds, pauses && entry.emitter->isEndless(), entry.emitter->getSettleSeconds(), entry.emitter->changes);
    }

    return false;
}

std::optional<math::Rect2D> ParticlesComponent2D::Pool::getDrawnArea(const Entry& entry) {
    return entry.system ? entry.system->getDrawnArea() : entry.emitter->getDrawnArea();
}

void ParticlesComponent2D::Pool::measureRoom(Entry& entry) {
    const std::optional<math::Rect2D> area = getDrawnArea(entry);
    if (!area) {
        entry.pause.forgetRoom();
        return;
    }

    if (!area->isEmpty()) {
        entry.pause.take(area->translated(-(entry.system ? entry.system->getPosition() : entry.emitter->position)));
    }
}

bool ParticlesComponent2D::Pool::isAnimating(std::span<const std::uint8_t> active) const {
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        if (active[index] != 0 && !entry.pause.isPaused() && ((entry.system && entry.system->isAlive()) || (entry.emitter && entry.emitter->isAlive()))) {
            return true;
        }
    }

    return false;
}

// The particles fly in the world, away from their node, so their area comes into the space of the node by its inverse. Picking takes no particles, so they have no content.
std::optional<graphics2d::DrawablePool2D::Bounds> ParticlesComponent2D::Pool::getBounds(std::size_t index, const nodes2d::WorldState2D& world) const {
    const Entry& entry = entries[index];
    if ((!entry.system && !entry.emitter) || !world.transform.isInvertible()) {
        return std::nullopt;
    }

    // The room of paused particles stands for their area, so nobody walks through particles that hold still.
    const bool paused = entry.pause.isPaused();
    const std::optional<math::Rect2D>& room = entry.pause.getRoom();
    std::optional<math::Rect2D> area = paused && room ? room : getDrawnArea(entry);
    if (!area) {
        return std::nullopt;
    }

    // Paused particles come along with their node, so their room stands there, with half of its size more around it, where they go on before a view shows them.
    if (paused) {
        math::Rect2D around = room.value_or(math::Rect2D{});
        if (entry.pause.hasTurned()) {
            const float reach = math::Vec2{std::max(-around.getLeft(), around.getRight()), std::max(-around.getTop(), around.getBottom())}.getLength();
            around = {-reach, -reach, reach * 2.0F, reach * 2.0F};
        }

        area = around.translated(world.transform.getTranslation()).expanded(std::max({around.width, around.height, kLeastRoom}) * 0.5F);
    }

    const math::Transform2D inverse = world.transform.getInverse();
    const std::array<math::Vec2, 4> corners{inverse.apply(area->getMin()), inverse.apply({area->getRight(), area->y}), inverse.apply(area->getMax()), inverse.apply({area->x, area->getBottom()})};
    return Bounds{.drawn = math::Geometry2D::bounds(corners)};
}

// The particles take the layer of their node, which a layer offset adds to the layers of their own draws.
void ParticlesComponent2D::Pool::draw(graphics2d::Renderer2D& renderer, std::size_t index, const nodes2d::WorldState2D& world) {
    Entry& entry = entries[index];
    entry.pause.see();
    if (entry.pause.isPaused()) {
        place(entry, world.transform, Arrival::Unseen);
    }

    if (world.layer != 0) {
        renderer.pushLayerOffset(world.layer);
    }

    if (entry.system) {
        entry.system->draw(renderer);
    } else if (entry.emitter) {
        entry.emitter->draw(renderer);
    }

    if (world.layer != 0) {
        renderer.popLayerOffset();
    }
}

} // namespace haylen::particles2d
