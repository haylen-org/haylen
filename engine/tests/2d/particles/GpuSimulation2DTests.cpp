#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/particles/Module2DProvider.hpp"
#include "haylen/2d/particles/Modules2DClient.hpp"
#include "haylen/2d/particles/ParticleEmitter2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ComputeProgram.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/MaterialShaders.hpp"
#include "support/Owners.hpp"

namespace haylen::particles2d {

// The emitters that simulate on the GPU, which the null device runs through the dispatches and the indirect draws they record.
class GpuSimulation2DTest : public ::testing::Test {
  protected:
    // A module of a plugin whose compute program, when it has one, blows every particle to the right.
    class Wind final : public Module2DProvider {
      public:
        void update(const Module2DClient::Step&) override {
            ++updates;
        }

        [[nodiscard]] std::span<const std::byte> getKernel() noexcept override {
            return std::as_bytes(std::span(kernel));
        }

        [[nodiscard]] std::string_view getKernelProgram() noexcept override {
            return "particles_wind";
        }

        void listOptions(HaylenSink options) noexcept override {
            const HaylenParticles2DModule2DOption speed{.header = {.type = HAYLEN_PARTICLES2D_MODULE2D_OPTION_TYPE, .flags = 0, .next = nullptr}, .name = {.data = "speed", .size = 5}, .value = {.x = 50.0F, .y = 0.0F, .z = 0.0F, .w = 0.0F}, .size = 1};
            options.write(options.user, &speed);
        }

        std::vector<std::uint8_t> kernel;
        int updates = 0;
    };

    // Plays the app of the test on a null device with the capabilities that the options give, or with every capability, until the programs of the simulation compiled, so the emitters of the test never hold their time.
    void start(test::EngineFixture::Options options = {}) {
        fixture.emplace(std::map<std::string, std::string>{}, nullptr, std::move(options));
        GpuSimulation2D& simulation = *plugin().getGpuSimulation();
        if (simulation.isAvailable()) {
            ASSERT_TRUE(fixture->frameUntil([&simulation] { return simulation.getPrograms().isReady(); }));
        }
    }

    [[nodiscard]] Particles2DPlugin& plugin() {
        return fixture->engine().getService<Particles2DPlugin>();
    }

    [[nodiscard]] graphics::Texture texture() {
        return fixture->engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));
    }

    [[nodiscard]] ParticleEmitter2D makeEmitter(EmitterConfig2D config) {
        config.simulation = EmitterConfig2D::Simulation::Gpu;
        return ParticleEmitter2D(std::move(config), 3, plugin().getGpuSimulation());
    }

    // Draws the emitters in a lit world canvas and returns the dispatches and the indirect draws of the frame. The scene keeps its own list, since it goes on drawing in the frames that a test plays afterwards.
    [[nodiscard]] std::pair<int, int> drawFrame(const std::vector<const ParticleEmitter2D*>& emitters) {
        // clang-format off
        static_cast<void>(test::FrameRenderer::renderOnce(*fixture, [emitters](core::Engine& engine) {
            graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(graphics2d::Camera2D{}, {.ambientLight = math::Color{0.2F, 0.2F, 0.3F, 1.0F}});
            for (const ParticleEmitter2D* emitter : emitters) {
                emitter->draw(renderer);
            }
        }));
        // clang-format on
        EXPECT_EQ(fixture->engine().getError(), nullptr);
        const gpu::NullDevice::FrameRecord& frame = dynamic_cast<const gpu::NullDevice&>(fixture->engine().getGraphics().getGpu()).getLastFrame();
        int indirect = 0;
        for (const gpu::NullDevice::PassRecord& pass : frame.passes) {
            indirect += pass.indirectDraws;
        }

        return {frame.dispatches, indirect};
    }

    Wind wind;
    std::optional<test::EngineFixture> fixture;
    std::shared_ptr<physics2d::box2d::Backend2D> backend = std::make_shared<physics2d::box2d::Backend2D>();
};

// A step plans, moves, marks, scans, compacts and spawns in six dispatches, the first draw of a frame writes the records of the sprites in two more, and the sprites draw through the arguments that the GPU wrote, while the count of the particles arrives from the GPU a few frames later.
TEST_F(GpuSimulation2DTest, DispatchesTheStepsOfAnEmitterAndDrawsItsParticlesIndirectly) {
    start();
    ASSERT_TRUE(plugin().getGpuSimulation()->isAvailable());
    ParticleEmitter2D emitter = makeEmitter({.texture = texture(), .rate = 100.0F, .maxParticles = 256, .lifetime = {1.0F, 1.0F}, .light = EmitterConfig2D::Light{}});
    EXPECT_EQ(emitter.getSimulation(), EmitterConfig2D::Simulation::Gpu);
    const graphics2d::Renderer2D& renderer = fixture->engine().getService<graphics2d::Renderer2D>();

    emitter.update(0.1F);
    EXPECT_EQ(drawFrame({&emitter}), std::make_pair(8, 1));
    EXPECT_EQ(renderer.getStats().lights, 1U);
    EXPECT_THROW(static_cast<void>(emitter.getPositions()), std::logic_error);
    EXPECT_THROW(static_cast<void>(emitter.getParticle(0)), std::logic_error);

    // The null device counts no particle, so once its count arrives the emitter holds none and stays alive only while it emits.
    emitter.emitting = false;
    EXPECT_TRUE(emitter.isAlive());
    EXPECT_TRUE(fixture->frameUntil([&emitter] { return !emitter.isAlive(); }));
    EXPECT_EQ(emitter.getCount(), 0U);
    EXPECT_EQ(drawFrame({&emitter}), std::make_pair(0, 0));
    EXPECT_EQ(renderer.getStats().lights, 0U) << "The light goes out with the last particle.";
}

// While its programs compile in the background, an emitter holds its time and its bursts and the frame is incomplete, and once they compiled it goes on as an emitter that never waited: the burst it held spawns with its first step.
TEST_F(GpuSimulation2DTest, HoldsItsTimeAndItsBurstsWhileItsProgramsCompile) {
    fixture.emplace();
    fixture->device().getGpu().holdPipelines(true);
    const EmitterConfig2D config{.texture = texture(), .rate = 100.0F, .maxParticles = 256, .lifetime = {1.0F, 1.0F}};
    ParticleEmitter2D waiting = makeEmitter(config);
    waiting.emitting = false;
    waiting.burst(12);
    for (int frame = 0; frame < 3; ++frame) {
        waiting.update(0.1F);
        EXPECT_EQ(drawFrame({&waiting}), std::make_pair(0, 0));
        EXPECT_FALSE(fixture->engine().isFrameComplete());
    }

    EXPECT_TRUE(waiting.isAlive()) << "The burst that it holds is still to come.";

    fixture->device().getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture->frameUntil([this] { return plugin().getGpuSimulation()->getPrograms().isReady(); }));
    ParticleEmitter2D direct = makeEmitter(config);
    direct.emitting = false;
    direct.burst(12);
    direct.update(0.1F);
    const std::pair<int, int> drawn = drawFrame({&direct});
    EXPECT_GT(drawn.first, 0);
    waiting.update(0.1F);
    EXPECT_EQ(drawFrame({&waiting}), drawn);
    EXPECT_TRUE(fixture->engine().isFrameComplete());
}

// Bursts, sub-emitters, ribbons, the lights of particles and collisions with a physics world all run on the GPU, and every part draws through the arguments of its emitter.
TEST_F(GpuSimulation2DTest, RunsEveryBuiltInModuleOnTheGpu) {
    start();
    auto world = std::make_shared<physics2d::PhysicsWorld2D>(physics2d::WorldSettings2D{}, backend);
    static_cast<void>(world->addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{20.0F, 400.0F}}), .position = {100.0F, 0.0F}}));
    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .rate = 0.0F, .maxParticles = 64, .lifetime = {0.5F, 0.5F}});
    ParticleEmitter2D emitter = makeEmitter({.texture = texture(), .rate = 0.0F, .maxParticles = 32, .lifetime = {0.2F, 0.2F}, .speed = {400.0F, 400.0F}, .direction = 0.0F, .collision = {.type = EmitterConfig2D::Collision::Type::World}, .particleOrder = EmitterConfig2D::ParticleOrder::NewestFirst, .subEmitters = {{.config = spark, .trigger = EmitterConfig2D::SubEmitter::Trigger::Death, .count = {2, 2}}}, .trail = {.length = 4}, .particleLights = EmitterConfig2D::ParticleLights{.max = 8}});
    emitter.setCollisionWorld(world);
    emitter.burst(8);
    emitter.update(0.1F);
    EXPECT_EQ(emitter.getSimulation(), EmitterConfig2D::Simulation::Gpu);

    // The emitter draws its sprites, its ribbons and its lights, and the sub-emitter that its births fed draws its sprites.
    const auto [dispatches, indirect] = drawFrame({&emitter});
    EXPECT_GT(dispatches, 0);
    EXPECT_EQ(indirect, 4);
}

// The compute program of a module runs after the motion of every step, with the program that the simulation keeps for every emitter of the module, and a module without one is refused with the names of its plugin and itself.
TEST_F(GpuSimulation2DTest, RunsTheComputeProgramsOfTheModulesOfPlugins) {
    start();
    const Modules2DClient modules = fixture->engine().getClient<Modules2DClient>();
    modules.add("test.wind", wind.getClient(), test::Owners::make(fixture->engine()));
    try {
        static_cast<void>(makeEmitter({.texture = texture(), .modules = {plugin().findModule("test.wind")}}));
        ADD_FAILURE() << "An emitter on the GPU took a module without a compute program.";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string_view(error.what()).find("The particle module \"test.wind\" of the plugin \"test\" gives no compute program"), std::string_view::npos) << error.what();
    }

    wind.kernel = test::MaterialShaders::read("particles-wind");
    ParticleEmitter2D emitter = makeEmitter({.texture = texture(), .rate = 100.0F, .lifetime = {1.0F, 1.0F}, .modules = {plugin().findModule("test.wind")}});
    const graphics::ComputeProgram& program = plugin().getGpuSimulation()->getModuleKernels().get({.module = "test.wind", .package = wind.getKernel(), .program = wind.getKernelProgram()});
    ASSERT_TRUE(fixture->frameUntil([&] { return program.isReady(fixture->engine().getGraphics()); }));
    emitter.update(0.1F);
    EXPECT_EQ(drawFrame({&emitter}), std::make_pair(9, 1));
    EXPECT_EQ(wind.updates, 0);
}

// A device that binds small buffers plays the effect with as many particles as one holds, fewer where they leave trails, which the emitter and the simulation tell.
TEST_F(GpuSimulation2DTest, HoldsTheParticlesThatTheBuffersOfTheDeviceTake) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxStorageBufferSize = std::size_t{8} << 20U;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    start({.gpuDevice = makeDevice});
    const std::size_t most = plugin().getGpuSimulation()->getSupport().maxParticles;
    EXPECT_EQ(most, (std::size_t{8} << 20U) / 64U);

    const auto spark = std::make_shared<EmitterConfig2D>(EmitterConfig2D{.texture = texture(), .maxParticles = 200000});
    const EmitterConfig2D::SubEmitter death{.config = spark};
    ParticleEmitter2D emitter = makeEmitter({.texture = texture(), .rate = 100.0F, .maxParticles = 200000, .subEmitters = {death, death, death}});
    EXPECT_EQ(emitter.getConfig().maxParticles, most);
    emitter.update(0.1F);
    EXPECT_GT(drawFrame({&emitter}).first, 0);

    ParticleEmitter2D ribbons = makeEmitter({.texture = texture(), .rate = 100.0F, .maxParticles = 200000, .trail = {.length = 4}});
    EXPECT_LT(ribbons.getConfig().maxParticles, most);
    ribbons.update(0.1F);
    EXPECT_GT(drawFrame({&ribbons}).first, 0);
}

// A device without compute programs runs the emitters that ask for the GPU on the CPU, which they tell, and an emitter that asks for the GPU without the simulation of the plugin is refused.
TEST_F(GpuSimulation2DTest, SimulatesOnTheCpuWhereTheDeviceRunsNoComputePrograms) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.compute = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    start({.gpuDevice = makeDevice});
    const std::shared_ptr<GpuSimulation2D>& simulation = plugin().getGpuSimulation();
    EXPECT_FALSE(simulation->isAvailable());
    EXPECT_THROW(static_cast<void>(simulation->getProgram(GpuSimulation2D::Program::Simulate)), std::logic_error);

    const graphics::Texture white = texture();
    ParticleEmitter2D emitter({.texture = white, .rate = 100.0F, .simulation = EmitterConfig2D::Simulation::Gpu, .lifetime = {1.0F, 1.0F}}, 3, simulation);
    emitter.update(0.1F);
    EXPECT_EQ(emitter.getSimulation(), EmitterConfig2D::Simulation::Cpu);
    EXPECT_EQ(emitter.getCount(), 10U);
    EXPECT_EQ(emitter.getPositions().size(), 10U);

    EXPECT_THROW(ParticleEmitter2D({.texture = white, .simulation = EmitterConfig2D::Simulation::Gpu}), std::invalid_argument);
}

} // namespace haylen::particles2d
