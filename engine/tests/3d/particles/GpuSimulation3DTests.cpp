#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/particles/EmitterSimulation3D.hpp"
#include "3d/particles/GpuSimulation3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/graphics/WrittenCopies3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Modules3DClient.hpp"
#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/3d/particles/VectorField3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Easing.hpp"
#include "haylen/math/EasingCurve.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/ParticleDrift3D.hpp"

namespace haylen::particles3d {

// The emitters of 3D that simulate on the GPU, whose dispatches the null device counts without running them.
class GpuSimulation3DTest : public ::testing::Test {
  protected:
    using Simulation = EmitterConfig3D::Simulation;
    using Observer = EmitterConfig3D::Observer;

    static constexpr float kStep = 1.0F / 32.0F;

    // Plays the app of the test on a null device with the capabilities that the options give, or with every capability, until the programs of the simulation compiled, so the emitters of the test never hold their time.
    void start(test::EngineFixture::Options options = {}) {
        fixture.emplace(std::map<std::string, std::string>{}, nullptr, std::move(options));
        ASSERT_TRUE(fixture->readShaders3D());
        ASSERT_TRUE(compile());
    }

    // Plays frames until the programs compiled, which every simulation of the engine shares, or returns at once on a device that runs none.
    [[nodiscard]] bool compile() {
        const std::shared_ptr<GpuSimulation3D> simulation = makeSimulation();
        return simulation->getRefusal() || fixture->frameUntil([&simulation] { return simulation->isReady(true); });
    }

    [[nodiscard]] std::shared_ptr<GpuSimulation3D> makeSimulation() {
        core::Engine& engine = fixture->engine();
        return std::make_shared<GpuSimulation3D>(engine.getGraphics(), engine.getFrameComposer(), engine.getService<graphics3d::Graphics3DPlugin>().getShaders());
    }

    [[nodiscard]] Particles3DPlugin& plugin() {
        return fixture->engine().getService<Particles3DPlugin>();
    }

    // Shows the parts of the world and returns the dispatches of the frame that did.
    [[nodiscard]] int show(graphics3d::RenderWorld3D& world) {
        world.prepareParts();
        fixture->frames(1);
        EXPECT_EQ(fixture->engine().getError(), nullptr);
        return dynamic_cast<const gpu::NullDevice&>(fixture->engine().getGraphics().getGpu()).getLastFrame().dispatches;
    }

    test::ParticleDrift3D drift;
    std::optional<test::EngineFixture> fixture;
};

// A step plans, moves, marks, scans, compacts and spawns in six dispatches, and the copies of a frame take one. A frame without a step writes them once more, where their motion ends, and then nothing runs until something changes.
TEST_F(GpuSimulation3DTest, DispatchesTheStepsOfAnEmitterAndNothingOnceItRests) {
    start();
    EXPECT_EQ(plugin().getSupport().state, graphics3d::ViewEffect3D::Support::State::Supported);
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin().makeEmitter({.rate = 100.0F, .simulation = Simulation::Gpu, .lifetime = {0.2F, 0.2F}, .particleOrder = EmitterConfig3D::ParticleOrder::OldestFirst});
    world->addPart(emitter);
    EXPECT_EQ(emitter->getSimulation(), Simulation::Gpu);
    EXPECT_EQ(show(*world), 0);

    emitter->update(kStep);
    EXPECT_EQ(show(*world), 7);
    EXPECT_THROW(static_cast<void>(emitter->getPositions()), std::logic_error);

    // The count that arrives from the GPU counts as a change of what the emitter shows only where its particles shine.
    EXPECT_EQ(show(*world), 1);
    EXPECT_EQ(show(*world), 0);

    // The emitter dies with the last of its particles, without waiting for the GPU to count them.
    emitter->setEmitting(false);
    for (int step = 0; step < 8; ++step) {
        EXPECT_TRUE(emitter->isAlive()) << step;
        emitter->update(kStep);
    }

    EXPECT_FALSE(emitter->isAlive());
    EXPECT_EQ(emitter->getCount(), 0U);
    static_cast<void>(show(*world));
    emitter->update(kStep);
    EXPECT_EQ(show(*world), 0);
}

// An emitter that orders its particles from the farthest one sorts a few of them in one dispatch, between the one that measures them and the one that gathers them.
TEST_F(GpuSimulation3DTest, SortsTheParticlesOfASmallEmitterInOneDispatch) {
    start();
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin().makeEmitter({.rate = 100.0F, .maxParticles = 64, .simulation = Simulation::Gpu, .lifetime = {0.2F, 0.2F}});
    world->addPart(emitter);
    EXPECT_EQ(show(*world), 0);

    const graphics3d::Camera3D camera;
    world->seeParts({.world = world, .camera = camera, .pixels = {64.0F, 64.0F}, .viewer = {0.0F, 0.0F, 5.0F}});
    emitter->update(kStep);
    EXPECT_EQ(show(*world), 10);
}

// The ribbons of the trails draw as many segments as their particles may have, in a box that holds the way of the particles, and none of them shows before the first points or after a clear.
TEST_F(GpuSimulation3DTest, DrawsTheTrailsOfTheParticlesInsideTheWayTheyCame) {
    start();
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin().makeEmitter({.rate = 0.0F, .maxParticles = 16, .simulation = Simulation::Gpu, .lifetime = {4.0F, 4.0F}, .speed = {0.0F, 0.0F}, .gravity = {0.0F, -8.0F, 0.0F}, .trail = {.length = 8, .lifetime = 8.0F * kStep, .widthStart = 0.2F}});
    world->addPart(emitter);
    emitter->burst(1);
    for (int step = 0; step < 32; ++step) {
        emitter->update(kStep);
    }

    static_cast<void>(show(*world));
    const graphics3d::RenderWorld3D::Instances instances = world->getInstances();
    ASSERT_EQ(instances.meshes.size(), 2U);
    const std::size_t ribbons = instances.meshes[0].isWritten() ? 0 : 1;
    ASSERT_TRUE(instances.meshes[ribbons].isWritten());
    EXPECT_EQ(instances.visible[ribbons], 1);
    const math::Box3D& box = instances.meshes[ribbons].getBox();

    // The particle fell for a second to about 4 meters under the emitter, and its oldest point is about 2.5 meters under it.
    EXPECT_LE(box.min.y, -4.1F);
    EXPECT_GE(box.max.y, -2.4F);
    ASSERT_TRUE(instances.meshes[ribbons].getDrawRange().has_value());
    EXPECT_EQ(instances.meshes[ribbons].getDrawRange()->indexCount, 8U * 6U);

    emitter->clear();
    emitter->burst(1);
    static_cast<void>(show(*world));
    EXPECT_EQ(world->getInstances().visible[ribbons], 0);
}

// A device without compute programs simulates the emitters that ask for the GPU on the CPU, with the particles that the CPU draws, which the emitter and the plugin tell.
TEST_F(GpuSimulation3DTest, SimulatesOnTheCpuWhereTheDeviceRunsNoComputePrograms) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.compute = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    start({.gpuDevice = makeDevice});
    const Particles3DPlugin::Support support = plugin().getSupport();
    EXPECT_EQ(support.state, graphics3d::ViewEffect3D::Support::State::Fallback);
    EXPECT_EQ(support.maxParticles, graphics3d::Copies3D::kMaxCount);
    EXPECT_NE(support.reason.find("simulate on the CPU, since"), std::string::npos) << support.reason;

    const std::shared_ptr<ParticleEmitter3D> emitter = plugin().makeEmitter({.rate = 64.0F, .maxParticles = 1000000, .simulation = Simulation::Gpu});
    emitter->update(0.25F);
    EXPECT_EQ(emitter->getSimulation(), Simulation::Cpu);
    EXPECT_EQ(emitter->getConfig().maxParticles, graphics3d::Copies3D::kMaxCount);
    EXPECT_EQ(emitter->getPositions().size(), 16U);
}

// A device that binds small buffers plays the effect with as many particles as one holds, which the emitter and the plugin tell, and the records of its sub-emitters share one buffer.
TEST_F(GpuSimulation3DTest, HoldsTheParticlesThatTheBuffersOfTheDeviceTake) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxStorageBufferSize = std::size_t{8} << 20U;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    start({.gpuDevice = makeDevice});
    const std::size_t most = plugin().getSupport().maxParticles;
    EXPECT_EQ(most, (std::size_t{8} << 20U) / graphics3d::WrittenCopies3D::kRecordSize);

    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const auto smoke = std::make_shared<EmitterConfig3D>(EmitterConfig3D{.maxParticles = 1000000});
    const EmitterConfig3D::SubEmitter death{.config = smoke};
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin().makeEmitter({.rate = 100.0F, .maxParticles = 1000000, .simulation = Simulation::Gpu, .subEmitters = {death, death, death, death, death}});
    EXPECT_EQ(emitter->getSimulation(), Simulation::Gpu);
    EXPECT_EQ(emitter->getConfig().maxParticles, most);
    world->addPart(emitter);
    emitter->update(kStep);
    EXPECT_GT(show(*world), 0);
}

// What the compute programs do not run is refused with what to do about it, in the effect of a sub-emitter as well, whatever the device runs.
TEST_F(GpuSimulation3DTest, RefusesWhatOnlyTheCpuSimulates) {
    start();
    const auto world = std::make_shared<EmitterConfig3D>(EmitterConfig3D{.collision = {.type = EmitterConfig3D::Collision::Type::World}});
    const std::vector<std::pair<std::string_view, EmitterConfig3D>> cases{
        {"bodies of a physics world", *world},
        {"bodies of a physics world", {.subEmitters = {{.config = world}}}},
        {"watch its \"count\"", {.observers = {{.name = "old", .condition = Observer::Condition::Age, .above = 1.0F, .action = Observer::Action::Event}}}},
        {"from 1 to 65536 particles on the CPU and to 4194304 on the GPU", {.maxParticles = 5000000}},
    };
    for (auto [sentence, config] : cases) {
        config.simulation = Simulation::Gpu;
        try {
            static_cast<void>(plugin().makeEmitter(config));
            ADD_FAILURE() << "The emitter took what \"" << sentence << "\" refuses.";
        } catch (const std::invalid_argument& error) {
            EXPECT_NE(std::string_view(error.what()).find(sentence), std::string_view::npos) << error.what();
        }
    }

    EXPECT_THROW(ParticleEmitter3D({.simulation = Simulation::Gpu}), std::invalid_argument);
}

// An emitter runs the compute program of each module between the motion of its particles and the marks of the ones that live, in place of the module of the CPU, and refuses a module without one and a module that left.
TEST_F(GpuSimulation3DTest, RunsTheComputeProgramsOfTheModulesOfPlugins) {
    start();
    const HaylenOwner owner = fixture->engine().getClient<core::LifetimesClient>().create({.parent = 0, .next = nullptr});
    fixture->engine().getClient<Modules3DClient>().add("test.drift", drift.getClient(), owner);
    const EmitterConfig3D config{.rate = 100.0F, .simulation = Simulation::Gpu, .particleOrder = EmitterConfig3D::ParticleOrder::OldestFirst, .modules = {plugin().findModule("test.drift")}};
    try {
        static_cast<void>(plugin().makeEmitter(config));
        ADD_FAILURE() << "An emitter on the GPU took a module without a compute program.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string_view(error.what()).find("The particle module \"test.drift\" of the plugin \"test\" gives no compute program"), std::string_view::npos) << error.what();
    }

    drift.package = test::MaterialShaders::read("particles-drift3d");
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin().makeEmitter(config);
    world->addPart(emitter);

    // The emitter holds its time until the program of the module compiled, and its first step then takes one dispatch more than a step without modules.
    int dispatches = 0;
    // clang-format off
    EXPECT_TRUE(fixture->frameUntil([&] {
        emitter->update(kStep);
        dispatches = show(*world);
        return dispatches > 0;
    }));
    // clang-format on

    EXPECT_EQ(dispatches, 8);
    EXPECT_EQ(drift.updates, 0);

    // A module may keep particles young, so only a read of the GPU, which counts none on the null device, tells that they ended.
    emitter->setEmitting(false);
    // clang-format off
    EXPECT_TRUE(fixture->frameUntil([&emitter] {
        emitter->update(0.0F);
        return !emitter->isAlive();
    }));
    // clang-format on

    fixture->engine().getClient<core::LifetimesClient>().end(owner);
    EXPECT_THROW(emitter->update(kStep), std::logic_error);
}

// While its programs compile in the background, a system holds its time and its bursts and the frame is incomplete, and once they compiled it goes on as one that never waited: the burst that it held spawns with its first step.
TEST_F(GpuSimulation3DTest, HoldsItsTimeAndItsBurstsWhileItsProgramsCompile) {
    fixture.emplace();
    ASSERT_TRUE(fixture->readShaders3D());
    fixture->device().getGpu().holdPipelines(true);
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    ParticleEffect3D effect;
    effect.config = {.rate = 100.0F, .simulation = Simulation::Gpu, .lifetime = {1.0F, 1.0F}};
    // clang-format off
    const auto play = [this, &effect] {
        const std::shared_ptr<ParticleSystem3D> system = plugin().makeSystem(effect, 1);
        system->setEmitting(false);
        system->getEmitter(0)->burst(12);
        return system;
    };
    // clang-format on
    const std::shared_ptr<ParticleSystem3D> waiting = play();
    world->addPart(waiting);
    for (int frame = 0; frame < 3; ++frame) {
        waiting->update(kStep);
        EXPECT_EQ(show(*world), 0);
        EXPECT_FALSE(fixture->engine().isFrameComplete());
    }

    EXPECT_TRUE(waiting->isAlive()) << "The burst that it holds is still to come.";

    // An emitter that moves 1 meter in an update while it waits passes the 32 meters per second on to a burst.
    const std::shared_ptr<GpuSimulation3D> shared = makeSimulation();
    EmitterSimulation3D moving({.rate = 0.0F, .simulation = Simulation::Gpu, .lifetime = {1.0F, 1.0F}, .speed = {0.0F, 0.0F}, .inheritVelocity = 1.0F, .startSize = {0.1F, 0.1F}, .endSize = {0.1F, 0.1F}}, 1, shared);
    ASSERT_TRUE(moving.isWaiting());
    moving.place.position = {1.0F, 0.0F, 0.0F};
    moving.hold(kStep);
    moving.burst(12);

    fixture->device().getGpu().holdPipelines(false);
    ASSERT_TRUE(compile());
    world->removePart(*waiting);
    const std::shared_ptr<ParticleSystem3D> direct = play();
    world->addPart(direct);
    direct->update(kStep);
    const int dispatches = show(*world);
    EXPECT_GT(dispatches, 0);

    world->removePart(*direct);
    world->addPart(waiting);
    waiting->update(kStep);
    EXPECT_EQ(show(*world), dispatches);
    EXPECT_TRUE(fixture->engine().isFrameComplete());

    ASSERT_TRUE(fixture->frameUntil([&moving] { return !moving.isWaiting(); }));
    EmitterSimulation3D::Sink silent;
    moving.update(kStep, nullptr, silent);
    const std::optional<graphics3d::WrittenCopies3D> copies = moving.getGpu()->writeCopies(moving.place, std::nullopt);
    ASSERT_TRUE(copies.has_value());
    EXPECT_GT(copies->bounds.max.x, 1.9F) << "The burst left without the velocity of the emitter.";
}

// The CPU knows no particle of the GPU, so views leave its copies out by a box that holds every place that a particle may reach. The particles of the same emitter on the CPU never leave it.
TEST_F(GpuSimulation3DTest, HoldsEveryPlaceThatAParticleMayReachInItsBox) {
    using Collision = EmitterConfig3D::Collision;
    using Shape = EmitterConfig3D::Shape;
    start();
    const std::shared_ptr<GpuSimulation3D> shared = makeSimulation();
    const std::vector<std::pair<std::string_view, EmitterConfig3D>> cases{
        {"solid", {.speed = {0.0F, 2.0F}, .gravity = {0.0F, -9.81F, 0.0F}, .collision = {.type = Collision::Type::Field, .bounce = 0.5F}, .shape = Shape::Sphere, .shapeSize = {0.5F, 0.0F, 0.0F}}}, {"wind", {.speed = {1.0F, 1.0F}, .spread = 6.0F, .damping = 8.0F}}, {"push", {.speed = {1.0F, 1.0F}, .spread = 6.0F}}, {"a size that swings back", {.speed = {0.0F, 0.0F}, .startSize = {1.0F, 1.0F}, .endSize = {0.0F, 0.0F}, .sizeCurve = math::EasingCurve(math::Easing::Type::BackIn)}}, {"gravity", {.speed = {2.0F, 5.0F}, .spread = 6.0F, .gravity = {0.0F, -9.81F, 0.0F}}}, {"damping", {.speed = {8.0F, 8.0F}, .damping = 4.0F, .shape = Shape::Box, .shapeSize = {1.0F, 2.0F, 3.0F}}}, {"growth", {.speed = {1.0F, 1.0F}, .damping = -1.0F, .shape = Shape::Ring, .shapeSize = {2.0F, 0.0F, 0.0F}, .shapeThickness = 0.5F}}, {"forces", {.radialAcceleration = {4.0F, 4.0F}, .tangentialAcceleration = {-3.0F, 3.0F}, .turbulence = {.strength = 6.0F, .frequency = 0.5F}, .attractors = {{.position = {4.0F, 4.0F, 0.0F}, .strength = 12.0F, .radius = 20.0F}}, .shape = Shape::Cone, .shapeSize = {1.0F, 2.0F, 0.0F}}}, {"floor", {.gravity = {0.0F, -20.0F, 0.0F}, .collision = {.type = Collision::Type::Floor, .y = 1.0F, .bounce = 1.0F}}}, {"bounds", {.speed = {6.0F, 6.0F}, .spread = 6.0F, .collision = {.type = Collision::Type::Bounds, .area = {{-1.0F, 2.0F, -1.0F}, {1.0F, 3.0F, 1.0F}}, .bounce = 0.5F}}}, {"wrap", {.speed = {6.0F, 6.0F}, .bounds = math::Box3D{{-2.0F, -5.0F, -2.0F}, {2.0F, 1.0F, 2.0F}}, .boundsMode = EmitterConfig3D::BoundsMode::Wrap}}, {"wrap around a solid", {.speed = {6.0F, 6.0F}, .collision = {.type = Collision::Type::Field}, .bounds = math::Box3D{{-2.0F, -5.0F, -2.0F}, {2.0F, 1.0F, 2.0F}}, .boundsMode = EmitterConfig3D::BoundsMode::Wrap}}, {"local", {.gravity = {0.0F, -9.81F, 0.0F}, .localSpace = true}}, {"stretch", {.speed = {10.0F, 10.0F}, .speedCurve = math::EasingCurve{math::Easing::Type::BackIn}, .inheritVelocity = 1.0F, .stretch = 0.5F, .facing = EmitterConfig3D::Facing::Velocity}},
    };
    const auto ball = std::make_shared<procedural3d::DistanceField3D>(procedural3d::DistanceField3D::Options{.width = 17, .height = 17, .depth = 17, .origin = {-2.0F, -2.0F, -2.0F}});
    ball->apply({.shape = {.radius = 1.5F}});
    const auto gale = std::make_shared<VectorField3D>(VectorField3D::Options{.width = 2, .height = 2, .depth = 2, .area = {{-90.0F, -90.0F, -90.0F}, {90.0F, 90.0F, 90.0F}}}, [](math::Vec3) { return math::Vec3{0.0F, 6.0F, 0.0F}; });
    for (auto [name, config] : cases) {
        config.rate = 60.0F;
        config.lifetime = {0.5F, 1.0F};
        const std::shared_ptr<ParticleEmitter3D> onCpu = plugin().makeEmitter(config, 5);
        config.simulation = Simulation::Gpu;
        EmitterSimulation3D onGpu(config, 5, shared);
        onCpu->setScale(1.5F);
        onGpu.place.scale = 1.5F;
        onCpu->setCollisionField({.field = ball});
        onGpu.setCollisionField({.field = ball});
        if (name == "wind" || name == "push") {
            const PlacedVectorField3D placed{.field = gale, .grip = name == "wind" ? 4.0F : 0.0F};
            onCpu->setVectorField(placed);
            onGpu.setVectorField(placed);
        }

        EmitterSimulation3D::Sink silent;
        // A life takes at most 32 steps, so the steps after it draw particles that took the places of the ones that ended.
        for (int step = 0; step < 40; ++step) {
            const float along = static_cast<float>(step) * kStep;
            const math::Vec3 at{along * 4.0F, 0.0F, 0.0F};
            const math::Quat turn = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, along);
            onCpu->setPosition(at);
            onCpu->setRotation(turn);
            onCpu->update(kStep);
            onGpu.place.position = at;
            onGpu.place.setRotation(turn);
            onGpu.update(kStep, nullptr, silent);

            const std::optional<graphics3d::WrittenCopies3D> copies = onGpu.getGpu()->writeCopies(onGpu.place, std::nullopt);
            ASSERT_TRUE(copies.has_value() || onCpu->getCount() == 0) << name << " at step " << step;
            for (std::size_t index = 0; index < onCpu->getCount(); ++index) {
                const ParticleEmitter3D::Particle particle = onCpu->getParticle(index);
                const float reach = std::hypot(particle.size.x, particle.size.y) * 0.5F;
                ASSERT_TRUE(copies->bounds.expanded(1e-3F - reach).contains(particle.position)) << name << " at step " << step << " with the particle at " << particle.position.x << ", " << particle.position.y << ", " << particle.position.z;
            }

            fixture->frames(1);
        }

        EXPECT_EQ(fixture->engine().getError(), nullptr) << name;
    }
}

} // namespace haylen::particles3d
