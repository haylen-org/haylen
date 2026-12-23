#include "3d/particles/EmitterView3D.hpp"

#include <algorithm>
#include <cmath>

#include "3d/particles/EmitterSimulation3D.hpp"
#include "3d/particles/GpuEmitter3D.hpp"
#include "3d/particles/ParticleKit3D.hpp"
#include "3d/particles/ParticleLook3D.hpp"

namespace haylen::particles3d {

void EmitterView3D::see(const graphics3d::RenderWorld3D::View& seen) noexcept {
    const bool onScreen = seen.screenOrder.has_value();
    if (!viewer || (onScreen && !viewerOnScreen)) {
        viewer = seen.viewer;
        viewerOnScreen = onScreen;
    }
}

void EmitterView3D::prepare(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit) {
    const Shown now{.revision = simulation.getRevision(), .look = simulation.getLookRevision(), .position = simulation.place.position, .rotation = simulation.place.getRotation(), .scale = simulation.place.scale};
    if (!started || now.look != shown.look) {
        hideSurfaces(world);
        showSurfaces(world, simulation, kit);

        // The sub-emitters join the world again after their emitter, so they always draw over it where both are as far from the camera.
        for (const Child& child : children) {
            child.view->started = false;
        }
    }

    const bool changed = !started || now != shown;
    const bool moved = sorts && viewer && viewer != sortedFor;
    if (moved) {
        sortedFor = viewer;
    }

    GpuEmitter3D* gpu = simulation.getGpu();
    if (gpu != nullptr) {
        // An emitter that ended asks for no depth, so the views of its world stop drawing one.
        const bool collides = simulation.getConfig().collision.type == EmitterConfig3D::Collision::Type::Depth && simulation.isAlive();
        gpu->setSceneDepth(collides ? world.requestSceneDepth() : nullptr);

        // The copies that moved write once more as the particles rest, so their motion ends with them.
        if (changed || moved || gpu->hasMovingCopies()) {
            writeGpuCopies(world, simulation, *gpu);
        }
    } else if (changed || moved) {
        writeCopies(world, simulation);
    }

    if (changed) {
        writeTrails(world, simulation, kit);
        writeLights(world, simulation);
    }

    prepareChildren(world, simulation, kit);
    shown = now;
    started = true;
    viewer.reset();
    viewerOnScreen = false;
}

void EmitterView3D::prepareChildren(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit) {
    const std::span<const std::shared_ptr<EmitterSimulation3D>> shownChildren = simulation.getChildren();
    for (std::size_t index = shownChildren.size(); index < children.size(); ++index) {
        children[index].view->leave(world);
    }

    children.resize(shownChildren.size());
    for (std::size_t index = 0; index < children.size(); ++index) {
        Child& child = children[index];
        if (child.simulation.lock() != shownChildren[index]) {
            if (child.view) {
                child.view->leave(world);
            }

            child = {.simulation = shownChildren[index], .view = std::make_unique<EmitterView3D>()};
        }

        child.view->viewer = viewer;
        child.view->viewerOnScreen = viewerOnScreen;
        child.view->prepare(world, *shownChildren[index], kit);
    }
}

void EmitterView3D::showSurfaces(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit) {
    const EmitterConfig3D& config = simulation.getConfig();
    ParticleKit3D::Look look{.blend = config.blend, .lit = config.lit, .softDistance = config.softDistance, .renderOrder = config.renderOrder};
    graphics3d::RenderWorld3D::InstanceOptions options;
    options.mesh = config.mesh.isValid() ? config.mesh : kit.getQuad();
    options.materials = config.materials;
    if (options.materials.empty()) {
        material = kit.getMaterial(look, config.texture);
        options.materials = {*material};
    }

    options.layers = config.layers;
    options.castsShadows = config.castsShadows;
    options.receivesShadows = config.receivesShadows;
    options.visible = false;
    particles = world.add(options);
    sorts = ParticleLook3D::sorts(config);

    if (config.trail.length > 0) {
        look.surface = ParticleKit3D::Surface::Ribbon;
        trailMaterial = kit.getMaterial(look, config.trail.texture);
        const RibbonMesh3D::Writer writer = simulation.getGpu() != nullptr ? RibbonMesh3D::Writer::Gpu : RibbonMesh3D::Writer::Cpu;
        ribbons.reserve(kit.getDevice(), config.maxParticles, config.trail.length + 1, writer);
        options.mesh = ribbons.getMesh();
        options.materials = {*trailMaterial};
        trails = world.add(options);
    }
}

void EmitterView3D::hideSurfaces(graphics3d::RenderWorld3D& world) noexcept {
    world.remove(particles);
    world.remove(trails);
    particles = {};
    trails = {};
    material.reset();
    trailMaterial.reset();
}

void EmitterView3D::hideLights(graphics3d::RenderWorld3D& world) noexcept {
    for (const graphics3d::LightInstance3D light : lights) {
        world.removeLight(light);
    }

    lights.clear();
}

void EmitterView3D::leave(graphics3d::RenderWorld3D& world) noexcept {
    hideSurfaces(world);
    hideLights(world);
    for (const Child& child : children) {
        child.view->leave(world);
    }

    children.clear();
    started = false;
    viewer.reset();
    sortedFor.reset();
}

bool EmitterView3D::owns(graphics3d::MeshInstance3D instance) const noexcept {
    return (instance.isValid() && (instance == particles || instance == trails)) || std::ranges::any_of(children, [instance](const Child& child) { return child.view->owns(instance); });
}

void EmitterView3D::order(const EmitterSimulation3D& simulation) {
    const ParticleStore3D& store = simulation.getStore();
    places.resize(store.size());
    for (std::size_t index = 0; index < places.size(); ++index) {
        places[index] = {0.0F, static_cast<std::uint32_t>(index)};
    }

    if (simulation.getConfig().particleOrder == EmitterConfig3D::ParticleOrder::NewestFirst) {
        std::ranges::reverse(places);
        return;
    }

    if (!sorts || !sortedFor) {
        return;
    }

    for (auto& [distance, index] : places) {
        distance = math::Vec3::distanceSquared(simulation.place.toWorld(store.positions[index]), *sortedFor);
    }

    // Two particles as far as each other keep the order of their births, so they never swap from one frame to the next.
    std::ranges::sort(places, [](const auto& lhs, const auto& rhs) { return lhs.first != rhs.first ? lhs.first > rhs.first : lhs.second < rhs.second; });
}

math::Vec3 EmitterView3D::getAcross(math::Vec3 direction) noexcept {
    const math::Vec3 helper = std::fabs(direction.y) < 0.99F ? math::Vec3::up() : math::Vec3::right();
    const math::Vec3 across = math::Vec3::cross(helper, direction);
    return across / across.getLength();
}

// The matrix of a quad holds what the shader turns it by: the width and the turn or the direction in the first axis, and the height in the second. The third axis makes room in the bounds of the copy for every way the quad may face.
math::Mat4 EmitterView3D::placeQuad(const EmitterSimulation3D& simulation, std::size_t index) {
    const EmitterConfig3D& config = simulation.getConfig();
    const ParticleStore3D& store = simulation.getStore();
    const math::Vec3 at = simulation.place.toWorld(store.positions[index]);
    const math::Vec2 extent = ParticleLook3D::getExtent(config, store, index);
    if (config.facing == EmitterConfig3D::Facing::Velocity) {
        const math::Vec3 motion = simulation.place.toWorldDirection(ParticleLook3D::getVelocity(config, store, index));
        const float speed = motion.getLength();
        const math::Vec3 along = speed > 0.0F ? motion / speed : math::Vec3::up();
        const math::Vec3 aside = getAcross(along);
        const math::Vec3 out = math::Vec3::cross(along, aside);
        return math::Mat4::fromColumns(math::Vec4::fromVec3(along * (extent.x + speed * config.stretch), 0.0F), math::Vec4::fromVec3(aside * extent.y, 0.0F), math::Vec4::fromVec3(out * extent.y, 0.0F), math::Vec4::fromVec3(at, 1.0F));
    }

    const float angle = ParticleLook3D::getRotation(config, store, index);
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    if (config.facing == EmitterConfig3D::Facing::Horizontal) {
        const math::Vec3 right{cosine, 0.0F, -sine};
        const math::Vec3 ahead{-sine, 0.0F, -cosine};
        return math::Mat4::fromColumns(math::Vec4::fromVec3(right * extent.x, 0.0F), math::Vec4::fromVec3(ahead * extent.y, 0.0F), {0.0F, extent.y, 0.0F, 0.0F}, math::Vec4::fromVec3(at, 1.0F));
    }

    const float reach = std::hypot(extent.x, extent.y);
    return math::Mat4::fromColumns({cosine * extent.x, sine * extent.x, 0.0F, 0.0F}, {-sine * extent.y, cosine * extent.y, 0.0F, 0.0F}, {reach, reach, reach, 0.0F}, math::Vec4::fromVec3(at, 1.0F));
}

math::Mat4 EmitterView3D::placeMesh(const EmitterSimulation3D& simulation, std::size_t index) {
    const EmitterConfig3D& config = simulation.getConfig();
    const ParticleStore3D& store = simulation.getStore();
    const math::Vec3 at = simulation.place.toWorld(store.positions[index]);
    const math::Vec2 extent = ParticleLook3D::getExtent(config, store, index);
    const float angle = ParticleLook3D::getRotation(config, store, index);
    math::Quat turn = math::Quat::identity();
    if (config.facing == EmitterConfig3D::Facing::Velocity) {
        const math::Vec3 motion = simulation.place.toWorldDirection(store.velocities[index]);
        const float speed = motion.getLength();
        const math::Vec3 along = speed > 0.0F ? motion / speed : math::Vec3::forward();
        const math::Vec3 up = std::fabs(along.y) < 0.99F ? math::Vec3::up() : math::Vec3::right();
        turn = math::Quat::lookRotation(along, up) * math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, angle);
    } else {
        turn = math::Quat::fromAxisAngle(store.axes[index], angle);
        turn = simulation.place.local ? simulation.place.getRotation() * turn : turn;
    }

    return math::Mat4::compose(at, turn, {extent.x, extent.y, extent.y});
}

void EmitterView3D::writeCopies(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation) {
    const EmitterConfig3D& config = simulation.getConfig();
    const ParticleStore3D& store = simulation.getStore();
    const std::size_t count = store.size();
    world.setVisible(particles, count > 0);
    if (count == 0) {
        return;
    }

    // The custom data of a quad holds its facing, in the order of the enum, as the whole part of its first number, and the region of its frame in the rest.
    order(simulation);
    copies.transforms.reserve(config.maxParticles);
    copies.tints.reserve(config.maxParticles);
    copies.customData.reserve(config.maxParticles);
    copies.transforms.resize(count);
    copies.tints.resize(count);
    copies.customData.resize(count);
    const bool draws = config.mesh.isValid();
    const auto facing = static_cast<float>(config.facing);
    for (std::size_t slot = 0; slot < count; ++slot) {
        const std::size_t index = places[slot].second;
        math::Vec4 frame = ParticleLook3D::getFrame(config, store, simulation.getFrames(), index);
        frame.x += draws ? 0.0F : facing;
        copies.transforms[slot] = draws ? placeMesh(simulation, index) : placeQuad(simulation, index);
        copies.tints[slot] = ParticleLook3D::getColor(config, store, index);
        copies.customData[slot] = frame;
    }

    // The copies stand at their places in the world, while a new origin of the world moved the instance.
    world.teleport(particles, math::Mat4::identity());
    world.setBatch(particles, copies);
}

void EmitterView3D::writeGpuCopies(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, GpuEmitter3D& gpu) {
    const std::optional<graphics3d::WrittenCopies3D> written = gpu.writeCopies(simulation.place, sorts ? sortedFor : std::nullopt);
    world.setVisible(particles, written.has_value());
    if (written) {
        world.teleport(particles, math::Mat4::identity());
        world.setBatch(particles, *written);
    }
}

void EmitterView3D::writeTrails(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit) {
    if (simulation.getConfig().trail.length == 0) {
        return;
    }

    if (GpuEmitter3D* gpu = simulation.getGpu(); gpu != nullptr) {
        const GpuEmitter3D::WrittenTrails written = gpu->writeTrails(simulation.place, ribbons.getMesh().getVertexBuffers().front()).value_or(GpuEmitter3D::WrittenTrails{});
        ribbons.showWritten(written.count, written.bounds);
    } else {
        fillRibbons(simulation, kit);
    }

    world.teleport(trails, math::Mat4::identity());
    world.setVisible(trails, !ribbons.isEmpty());

    // The trails sort with the particles, so they never change sides with them from one frame to the next.
    world.setSortPoint(trails, world.getBounds(particles).center);
}

void EmitterView3D::fillRibbons(const EmitterSimulation3D& simulation, ParticleKit3D& kit) {
    const EmitterConfig3D::ParticleTrail& trail = simulation.getConfig().trail;
    const ParticleStore3D& store = simulation.getStore();
    const EmitterPlace3D& place = simulation.place;
    ribbons.clear();
    for (std::size_t index = 0; index < store.size(); ++index) {
        const math::Color tint = ParticleLook3D::getColor(simulation.getConfig(), store, index);
        // clang-format off
        const auto add = [&](math::Vec3 position, float share) {
            const float width = (trail.widthStart + (trail.widthEnd - trail.widthStart) * share) * place.scale;
            ribbons.add({.position = place.toWorld(position), .width = width, .color = ParticleLook3D::blend(trail.colors, share) * tint, .along = share});
        };
        // clang-format on
        ribbons.start();
        add(store.positions[index], 0.0F);
        for (std::size_t point = 0; point < store.trailCounts[index]; ++point) {
            add(store.trails[index * trail.length + point], static_cast<float>(point + 1) / static_cast<float>(trail.length));
        }
    }

    ribbons.upload(kit.getDevice());
}

void EmitterView3D::addLight(const lighting3d::Light3D& light) {
    if (light.intensity > 0.0F && light.range > 0.0F) {
        wantedLights.push_back(light);
    }
}

void EmitterView3D::addParticleLight(const EmitterConfig3D::ParticleLights& settings, math::Color color, math::Vec3 position, float scale) {
    addLight({.type = lighting3d::Light3D::Type::Point, .color = color.withAlpha(1.0F), .intensity = settings.intensity * std::max(color.a, 0.0F), .position = position, .range = settings.radius * scale});
}

// The lights of the particles spread over all of them, so an emitter with more particles than lights shines everywhere.
void EmitterView3D::writeLights(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation) {
    const EmitterConfig3D& config = simulation.getConfig();
    const ParticleStore3D& store = simulation.getStore();
    const EmitterPlace3D& place = simulation.place;
    const GpuEmitter3D* gpu = simulation.getGpu();
    wantedLights.clear();
    if (config.light && simulation.hasParticles()) {
        const EmitterConfig3D::Light& light = *config.light;
        const math::Vec3 at = place.position + place.getRotation().rotate(light.offset) * place.scale;
        addLight({.type = lighting3d::Light3D::Type::Point, .color = light.color, .intensity = light.intensity * simulation.getLightStrength(), .position = at, .range = light.radius * place.scale});
    }

    if (config.particleLights && gpu != nullptr) {
        for (const GpuEmitter3D::Shining& shining : gpu->getShining()) {
            addParticleLight(*config.particleLights, shining.color, shining.position, place.scale);
        }
    } else if (config.particleLights) {
        const std::size_t count = store.size();
        const std::size_t most = std::min(config.particleLights->max, count);
        for (std::size_t light = 0; light < most; ++light) {
            const std::size_t index = light * count / most;
            addParticleLight(*config.particleLights, ParticleLook3D::getColor(config, store, index), place.toWorld(store.positions[index]), place.scale);
        }
    }

    while (lights.size() > wantedLights.size()) {
        world.removeLight(lights.back());
        lights.pop_back();
    }

    for (std::size_t index = 0; index < wantedLights.size(); ++index) {
        if (index < lights.size()) {
            world.setLight(lights[index], wantedLights[index]);
        } else {
            lights.push_back(world.addLight(wantedLights[index]));
        }
    }
}

} // namespace haylen::particles3d
