#include <lua.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/particles/Emitter.hpp"
#include "haylen/2d/particles/GpuSimulation2D.hpp"
#include "haylen/2d/particles/Particles2DPlugin.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkLua.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times particle emitters on the CPU: the simulation of one large emitter on one thread and on the job system, many small emitters, spawning, turbulence, attractors and collision, sub-emitters, the instances and trails that drawing builds, and emitters driven from Lua, and the same emitters on the GPU, whose rows time what their updates and draws cost the frame thread next to the time of the GPU. The frames that draw go through the null device of the headless platform or offscreen through the device that `--graphics-api` names, which adds the whole frame and the time of the GPU to their rows.
class ParticleBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-particle-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Particle Benchmark", "identifier": "com.haylen.app.particlebenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("particle-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });
        const graphics::Texture texture = engine.getGraphics().createTexture(graphics::Image(16, 16, math::Color::white()));

        gpu.printDevice(engine);
        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        BenchmarkTable::printTitles("Scene", BenchmarkGpu::kColumns);
        measureLarge(engine, texture, false);
        measureLarge(engine, texture, true);
        measureMany(engine, texture);
        measureSpawning(engine, texture);
        measureForces(engine, texture);
        measureSubEmitters(engine, texture);
        measureDraw(engine, gpu, texture);
        measureTrails(engine, gpu, texture);
        measureGpuSimulation(engine, gpu, texture);
        measureEmitter3D(engine);
        measureLua(engine);
        engine.stop();
        return 0;
    }

  private:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kFrames = 240;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // A fountain whose rate keeps about `count` particles alive, with gravity, damping and both accelerations, as busy effects use.
    [[nodiscard]] static particles2d::EmitterConfig fountain(const graphics::Texture& texture, std::size_t count) {
        return {
            .texture = texture,
            .rate = static_cast<float>(count) / 1.5F,
            .prewarm = 2.0F,
            .maxParticles = count + count / 4,
            .lifetime = {1.0F, 2.0F},
            .speed = {100.0F, 300.0F},
            .spread = 1.2F,
            .gravity = {0.0F, 400.0F},
            .radialAcceleration = {-20.0F, 20.0F},
            .tangentialAcceleration = {0.0F, 30.0F},
            .damping = 0.4F,
            .startSize = {8.0F, 12.0F},
            .endSize = {0.0F, 2.0F},
            .spin = {-2.0F, 2.0F},
            .colors = {math::Color::white(), math::Color{1.0F, 0.6F, 0.2F, 1.0F}, math::Color::transparent()},
            .shape = particles2d::EmitterConfig::Shape::Circle,
            .shapeSize = {20.0F, 0.0F},
        };
    }

    // Times each of `kFrames` updates of the emitters after one update that runs their prewarm.
    static void measureUpdates(std::string_view name, std::vector<particles2d::Emitter>& emitters, core::JobSystem* jobs) {
        for (particles2d::Emitter& emitter : emitters) {
            emitter.update(kStep);
        }

        // clang-format off
        BenchmarkTable::measureCold(name, kFrames, [&emitters, jobs] {
            for (particles2d::Emitter& emitter : emitters) {
                if (jobs != nullptr) {
                    emitter.update(kStep, *jobs);
                } else {
                    emitter.update(kStep);
                }
            }
        });
        // clang-format on
    }

    static void measureLarge(core::Engine& engine, const graphics::Texture& texture, bool parallel) {
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(fountain(texture, 100000), 1);
        measureUpdates(std::string("One emitter of 100000 particles, ") + (parallel ? "job system" : "one thread"), emitters, parallel ? &engine.getJobs() : nullptr);
    }

    static void measureMany(core::Engine& engine, const graphics::Texture& texture) {
        std::vector<particles2d::Emitter> emitters;
        for (std::uint64_t index = 0; index < 1000; ++index) {
            emitters.emplace_back(fountain(texture, 100), index);
        }

        measureUpdates("1000 emitters of 100 particles", emitters, &engine.getJobs());
    }

    // Short lives replace every particle several times per second, so the cost is mostly spawning.
    static void measureSpawning(core::Engine& engine, const graphics::Texture& texture) {
        particles2d::EmitterConfig config = fountain(texture, 20000);
        config.lifetime = {0.1F, 0.1F};
        config.rate = 200000.0F;
        config.prewarm = 0.0F;
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(config, 2);
        measureUpdates("Spawning 200000 particles per second", emitters, &engine.getJobs());
    }

    // Turbulence samples noise twice for every particle, and the attractor and the floor test every particle each step.
    static void measureForces(core::Engine& engine, const graphics::Texture& texture) {
        particles2d::EmitterConfig config = fountain(texture, 100000);
        config.turbulence = {.strength = 60.0F, .frequency = 0.01F, .speed = 0.5F};
        config.attractors = {{.position = {0.0F, -300.0F}, .strength = 200.0F, .radius = 400.0F}};
        config.collision = {.type = particles2d::EmitterConfig::Collision::Type::Floor, .y = 200.0F, .bounce = 0.3F};
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(config, 3);
        measureUpdates("One emitter of 100000 particles with turbulence, attractor, floor", emitters, &engine.getJobs());
    }

    // Every drop that reaches the ground spawns a splash of three particles in the emitter of its sub-emitter.
    static void measureSubEmitters(core::Engine& engine, const graphics::Texture& texture) {
        const auto splash = std::make_shared<particles2d::EmitterConfig>(particles2d::EmitterConfig{.texture = texture, .maxParticles = 20000, .lifetime = {0.2F, 0.4F}, .speed = {80.0F, 200.0F}, .spread = 1.4F, .gravity = {0.0F, 900.0F}});
        particles2d::EmitterConfig rain{.texture = texture, .rate = 2500.0F, .maxParticles = 4000, .lifetime = {2.0F, 2.0F}, .speed = {1200.0F, 1400.0F}, .direction = 1.6F, .spread = 0.04F, .bounds = math::Rect2D{-1000.0F, -100.0F, 2000.0F, 1100.0F}, .shape = particles2d::EmitterConfig::Shape::Rectangle, .shapeSize = {1000.0F, 10.0F}};
        rain.subEmitters = {{.config = splash, .trigger = particles2d::EmitterConfig::SubEmitter::Trigger::Death, .count = {3, 3}}};
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(rain, 4);
        measureUpdates("Rain of 2500 drops per second that splash where they die", emitters, &engine.getJobs());
    }

    // Every particle draws a ribbon through its last eight positions, which the emitter builds as one mesh.
    static void measureTrails(core::Engine& engine, BenchmarkGpu& gpu, const graphics::Texture& texture) {
        particles2d::EmitterConfig config = fountain(texture, 100);
        config.trail = {.length = 8, .lifetime = 0.3F};
        std::vector<particles2d::Emitter> emitters;
        for (std::uint64_t index = 0; index < 100; ++index) {
            emitters.emplace_back(config, index);
        }

        for (int frame = 0; frame < 30; ++frame) {
            for (particles2d::Emitter& emitter : emitters) {
                emitter.update(kStep);
            }
        }

        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const graphics2d::Camera camera;
        std::vector<double> milliseconds;
        gpu.resetFrames();

        for (int frame = 0; frame < kFrames; ++frame) {
            const auto began = std::chrono::steady_clock::now();
            engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
            renderer.beginWorld(camera);
            const auto start = std::chrono::steady_clock::now();

            for (const particles2d::Emitter& emitter : emitters) {
                emitter.draw(renderer);
            }

            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            engine.getFrameComposer().endFrame(engine.getWindow().isTransparent());
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        }

        BenchmarkTable::addRow("Drawing 100 emitters of 100 particles with trails", milliseconds, gpu.getColumns());
    }

    // Times the draw calls of the emitters alone, which build the instances of every particle, inside real frames.
    static void measureDraw(core::Engine& engine, BenchmarkGpu& gpu, const graphics::Texture& texture) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const graphics2d::Camera camera;
        for (const auto& [count, size] : {std::pair<std::size_t, std::size_t>{1, 100000}, std::pair<std::size_t, std::size_t>{1000, 100}}) {
            std::vector<particles2d::Emitter> emitters;
            for (std::size_t index = 0; index < count; ++index) {
                emitters.emplace_back(fountain(texture, size), index);
                emitters.back().update(kStep);
            }

            std::vector<double> milliseconds;
            gpu.resetFrames();

            for (int frame = 0; frame < kFrames; ++frame) {
                const auto began = std::chrono::steady_clock::now();
                engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
                renderer.beginWorld(camera);
                const auto start = std::chrono::steady_clock::now();

                for (const particles2d::Emitter& emitter : emitters) {
                    emitter.draw(renderer);
                }

                milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                engine.getFrameComposer().endFrame(engine.getWindow().isTransparent());
                gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
            }

            BenchmarkTable::addRow("Drawing " + std::to_string(count) + (count == 1 ? " emitter of " : " emitters of ") + std::to_string(size) + " particles", milliseconds, gpu.getColumns());
        }
    }

    // Updates and draws emitters that simulate on the GPU in real frames, a large one and many small ones, while the frame thread only records their dispatches and draws.
    static void measureGpuSimulation(core::Engine& engine, BenchmarkGpu& gpu, const graphics::Texture& texture) {
        particles2d::GpuSimulation2D& simulation = *engine.getService<particles2d::Particles2DPlugin>().getGpuSimulation();
        if (!simulation.isAvailable()) {
            std::printf("The emitters on the GPU are not measured, since %s.\n", simulation.getReason()->c_str());
            return;
        }

        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const graphics2d::Camera camera;
        for (const auto& [count, size] : {std::pair<std::size_t, std::size_t>{1, 100000}, std::pair<std::size_t, std::size_t>{1000, 100}}) {
            particles2d::EmitterConfig config = fountain(texture, size);
            config.simulation = particles2d::EmitterConfig::Simulation::Gpu;
            std::vector<particles2d::Emitter> emitters;
            for (std::size_t index = 0; index < count; ++index) {
                emitters.emplace_back(config, index, engine.getService<particles2d::Particles2DPlugin>().getGpuSimulation());
            }

            std::vector<double> milliseconds;
            gpu.resetFrames();

            // The frames end as the stage of their end does, which starts the uniform blocks of the simulation again.
            for (int frame = 0; frame < kFrames; ++frame) {
                const auto began = std::chrono::steady_clock::now();
                for (particles2d::Emitter& emitter : emitters) {
                    emitter.update(kStep);
                }

                engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
                renderer.beginWorld(camera);
                for (const particles2d::Emitter& emitter : emitters) {
                    emitter.draw(renderer);
                }

                milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
                engine.getFrameComposer().endFrame(engine.getWindow().isTransparent());
                simulation.endFrame();
                gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
            }

            BenchmarkTable::addRow("GPU simulation of " + std::to_string(count) + (count == 1 ? " emitter of " : " emitters of ") + std::to_string(size) + " particles, update and draw", milliseconds, gpu.getColumns());
        }
    }

    // An emitter of 3D that keeps about 50 thousand particles alive in a fountain, updated on the CPU and written into the batch of a mesh instance, sorted from the farthest to the nearest for an eye as blended particles draw.
    static void measureEmitter3D(core::Engine& engine) {
        particles3d::Emitter3D fountain({.maxParticles = 60000, .rate = 25000.0F, .shape = particles3d::Emitter3D::Shape::Cone, .lifetime = {1.5F, 2.5F}, .speed = {2.0F, 5.0F}, .gravity = {0.0F, -9.81F, 0.0F}, .drag = 0.2F, .startSize = {0.05F, 0.1F}, .endSize = {0.01F, 0.02F}, .spin = {-1.0F, 1.0F}});
        for (int frame = 0; frame < 180; ++frame) {
            fountain.update(kStep);
        }

        BenchmarkTable::measureCold("3D emitter of " + std::to_string(fountain.getCount()) + " particles, update", kFrames, [&fountain] { fountain.update(kStep); });

        graphics3d::RenderWorld3D world;
        const graphics3d::Mesh3D quad = graphics3d::Mesh3D::create(engine.getGraphics(), particles3d::Emitter3D::makeQuad());
        const graphics3d::MeshInstance3D sparks = world.add({.mesh = quad});
        BenchmarkTable::measureCold("3D emitter of " + std::to_string(fountain.getCount()) + " particles, sorted into a batch", kFrames, [&fountain, &world, &sparks] { fountain.writeTo(world, sparks, math::Vec3{0.0F, 2.0F, 10.0F}); });
    }

    // Updates many emitters from Lua every frame, one call each, which is what scenes full of effects cost the frame thread.
    static void measureLua(core::Engine& engine) {
        lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
        // clang-format off
        const char* setup = R"(
            local graphics = require('haylen.graphics')
            local particles2d = require('haylen.particles2d')
            benchmarkEmitters = {}
            for index = 1, 500 do
                benchmarkEmitters[index] = particles2d.newEmitter({
                    texture = graphics.whiteTexture(), rate = 40, prewarm = 2, lifetime = {1, 2}, speed = {50, 150}, spread = 1,
                    gravity = {0, 200}, startSize = 8, endSize = 0, colors = {'#FFFFFFFF', '#00FF8000'}, seed = index,
                })
                benchmarkEmitters[index].position = {index * 3, 0}
            end
            function benchmarkFrame()
                for index = 1, #benchmarkEmitters do
                    benchmarkEmitters[index]:update(1 / 60)
                end
            end
            benchmarkFrame()
        )";
        // clang-format on
        if (!BenchmarkLua::run(L, setup)) {
            return;
        }

        (void)BenchmarkLua::measureFrames(L, "500 emitters of about 60 particles updated from Lua", "benchmarkFrame", kFrames);
        (void)BenchmarkLua::run(L, "benchmarkEmitters = nil collectgarbage()");
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &ParticleBenchmark::run);
}

} // namespace haylen::bench
