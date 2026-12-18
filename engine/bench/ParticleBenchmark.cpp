#include <lua.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/particles/Emitter.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/plugins/Graphics2DPlugin.hpp"
#include "platform/headless/HeadlessHost.hpp"
#include "support/BenchmarkGpu.hpp"

namespace haylen::bench {

// Times particle emitters on the CPU: the simulation of one large emitter on one thread and on the job system, many small emitters, spawning, turbulence, attractors and collision, sub-emitters, the instances and trails that drawing builds, and emitters driven from Lua. The frames that draw go through the null device of the headless host or offscreen through the device that `--graphics-api` names, which adds the whole frame and the time of the GPU to their rows.
class ParticleBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        platform::HeadlessHost host(std::filesystem::temp_directory_path() / "haylen-particle-benchmark");
        host.launchProcess();
        gpu.install(host);
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Particle Benchmark", "identifier": "com.haylen.app.particlebenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("particle-benchmark", std::move(files));
        auto application = std::make_unique<lua::Application>();
        core::PluginSet plugins = core::Engine::createPlugins(host, *application);
        core::AppConfig config = core::AppConfig::fromPackage(*package, plugins.getConfigSections());
        application->configure(config);
        core::Engine engine(host, package, std::move(config), std::move(application), std::move(plugins));
        engine.start();
        const graphics::Texture texture = engine.getGraphics().createTexture(graphics::Image(16, 16, math::Color::white()));

        gpu.printDevice(engine);
        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        std::printf("%-62s %12s %8s %10s %10s\n", "Scene", "Average ms", "Frames", "Frame ms", "GPU ms");
        measureLarge(engine, texture, false);
        measureLarge(engine, texture, true);
        measureMany(engine, texture);
        measureSpawning(engine, texture);
        measureForces(engine, texture);
        measureSubEmitters(engine, texture);
        measureDraw(engine, host, gpu, texture);
        measureTrails(engine, host, gpu, texture);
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

    // Prints a row, whose frame and GPU columns only rows that draw whole frames fill.
    static void report(const std::string& name, double milliseconds, int frames, const std::string& frame = "-", const std::string& gpu = "-") {
        std::printf("%-62s %12.3f %8d %10s %10s\n", name.c_str(), milliseconds, frames, frame.c_str(), gpu.c_str());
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

    // Times `frames` updates of the emitters after one update that runs their prewarm.
    static double timeUpdates(std::vector<particles2d::Emitter>& emitters, core::JobSystem* jobs) {
        for (particles2d::Emitter& emitter : emitters) {
            emitter.update(kStep);
        }

        const auto start = std::chrono::steady_clock::now();

        for (int frame = 0; frame < kFrames; ++frame) {
            for (particles2d::Emitter& emitter : emitters) {
                if (jobs != nullptr) {
                    emitter.update(kStep, *jobs);
                } else {
                    emitter.update(kStep);
                }
            }
        }

        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kFrames;
    }

    static void measureLarge(core::Engine& engine, const graphics::Texture& texture, bool parallel) {
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(fountain(texture, 100000), 1);
        const double milliseconds = timeUpdates(emitters, parallel ? &engine.getJobs() : nullptr);
        report(std::string("One emitter of 100000 particles, ") + (parallel ? "job system" : "one thread"), milliseconds, kFrames);
    }

    static void measureMany(core::Engine& engine, const graphics::Texture& texture) {
        std::vector<particles2d::Emitter> emitters;
        for (std::uint64_t index = 0; index < 1000; ++index) {
            emitters.emplace_back(fountain(texture, 100), index);
        }

        report("1000 emitters of 100 particles", timeUpdates(emitters, &engine.getJobs()), kFrames);
    }

    // Short lives replace every particle several times per second, so the cost is mostly spawning.
    static void measureSpawning(core::Engine& engine, const graphics::Texture& texture) {
        particles2d::EmitterConfig config = fountain(texture, 20000);
        config.lifetime = {0.1F, 0.1F};
        config.rate = 200000.0F;
        config.prewarm = 0.0F;
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(config, 2);
        report("Spawning 200000 particles per second", timeUpdates(emitters, &engine.getJobs()), kFrames);
    }

    // Turbulence samples noise twice for every particle, and the attractor and the floor test every particle each step.
    static void measureForces(core::Engine& engine, const graphics::Texture& texture) {
        particles2d::EmitterConfig config = fountain(texture, 100000);
        config.turbulence = {.strength = 60.0F, .frequency = 0.01F, .speed = 0.5F};
        config.attractors = {{.position = {0.0F, -300.0F}, .strength = 200.0F, .radius = 400.0F}};
        config.collision = {.type = particles2d::EmitterConfig::Collision::Type::Floor, .y = 200.0F, .bounce = 0.3F};
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(config, 3);
        report("One emitter of 100000 particles with turbulence, attractor, floor", timeUpdates(emitters, &engine.getJobs()), kFrames);
    }

    // Every drop that reaches the ground spawns a splash of three particles in the emitter of its sub-emitter.
    static void measureSubEmitters(core::Engine& engine, const graphics::Texture& texture) {
        const auto splash = std::make_shared<particles2d::EmitterConfig>(particles2d::EmitterConfig{.texture = texture, .maxParticles = 20000, .lifetime = {0.2F, 0.4F}, .speed = {80.0F, 200.0F}, .spread = 1.4F, .gravity = {0.0F, 900.0F}});
        particles2d::EmitterConfig rain{.texture = texture, .rate = 2500.0F, .maxParticles = 4000, .lifetime = {2.0F, 2.0F}, .speed = {1200.0F, 1400.0F}, .direction = 1.6F, .spread = 0.04F, .bounds = math::Rect{-1000.0F, -100.0F, 2000.0F, 1100.0F}, .shape = particles2d::EmitterConfig::Shape::Rectangle, .shapeSize = {1000.0F, 10.0F}};
        rain.subEmitters = {{.config = splash, .trigger = particles2d::EmitterConfig::SubEmitter::Trigger::Death, .count = {3, 3}}};
        std::vector<particles2d::Emitter> emitters;
        emitters.emplace_back(rain, 4);
        report("Rain of 2500 drops per second that splash where they die", timeUpdates(emitters, &engine.getJobs()), kFrames);
    }

    // Every particle draws a ribbon through its last eight positions, which the emitter builds as one mesh.
    static void measureTrails(core::Engine& engine, platform::HeadlessHost& host, BenchmarkGpu& gpu, const graphics::Texture& texture) {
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

        graphics2d::Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        const graphics2d::Camera camera;
        double total = 0.0;
        gpu.resetFrames();

        for (int frame = 0; frame < kFrames; ++frame) {
            const auto began = std::chrono::steady_clock::now();
            engine.getFrameComposer().beginFrame(engine.getViewport(), math::Color::black());
            renderer.beginWorld(camera);
            const auto start = std::chrono::steady_clock::now();

            for (const particles2d::Emitter& emitter : emitters) {
                emitter.draw(renderer);
            }

            total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
            engine.getFrameComposer().endFrame(host.isFrameTransparent());
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        }

        report("Drawing 100 emitters of 100 particles with trails", total / kFrames, kFrames, gpu.formatFrameTime(), gpu.formatGpuTime());
    }

    // Times the draw calls of the emitters alone, which build the instances of every particle, inside real frames.
    static void measureDraw(core::Engine& engine, platform::HeadlessHost& host, BenchmarkGpu& gpu, const graphics::Texture& texture) {
        graphics2d::Renderer2D& renderer = engine.getService<haylen::plugins::Graphics2DPlugin>().getRenderer();
        const graphics2d::Camera camera;
        for (const auto& [count, size] : {std::pair<std::size_t, std::size_t>{1, 100000}, std::pair<std::size_t, std::size_t>{1000, 100}}) {
            std::vector<particles2d::Emitter> emitters;
            for (std::size_t index = 0; index < count; ++index) {
                emitters.emplace_back(fountain(texture, size), index);
                emitters.back().update(kStep);
            }

            double total = 0.0;
            gpu.resetFrames();

            for (int frame = 0; frame < kFrames; ++frame) {
                const auto began = std::chrono::steady_clock::now();
                engine.getFrameComposer().beginFrame(engine.getViewport(), math::Color::black());
                renderer.beginWorld(camera);
                const auto start = std::chrono::steady_clock::now();

                for (const particles2d::Emitter& emitter : emitters) {
                    emitter.draw(renderer);
                }

                total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
                engine.getFrameComposer().endFrame(host.isFrameTransparent());
                gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
            }

            report("Drawing " + std::to_string(count) + (count == 1 ? " emitter of " : " emitters of ") + std::to_string(size) + " particles", total / kFrames, kFrames, gpu.formatFrameTime(), gpu.formatGpuTime());
        }
    }

    // An emitter of 3D that keeps about 50 thousand particles alive in a fountain, updated on the CPU and written into the batch of a mesh instance, sorted from the farthest to the nearest for an eye as blended particles draw.
    static void measureEmitter3D(core::Engine& engine) {
        particles3d::Emitter3D fountain({.maxParticles = 60000, .rate = 25000.0F, .shape = particles3d::Emitter3D::Shape::Cone, .lifetime = {1.5F, 2.5F}, .speed = {2.0F, 5.0F}, .gravity = {0.0F, -9.81F, 0.0F}, .drag = 0.2F, .startSize = {0.05F, 0.1F}, .endSize = {0.01F, 0.02F}, .spin = {-1.0F, 1.0F}});
        for (int frame = 0; frame < 180; ++frame) {
            fountain.update(kStep);
        }

        const auto start = std::chrono::steady_clock::now();
        for (int frame = 0; frame < kFrames; ++frame) {
            fountain.update(kStep);
        }

        report("3D emitter of " + std::to_string(fountain.getCount()) + " particles, update", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kFrames, kFrames);

        graphics3d::RenderWorld3D world;
        const graphics3d::Mesh3D quad = graphics3d::Mesh3D::create(engine.getGraphics(), particles3d::Emitter3D::makeQuad());
        const graphics3d::MeshInstance3D sparks = world.add({.mesh = quad});
        const auto written = std::chrono::steady_clock::now();
        for (int frame = 0; frame < kFrames; ++frame) {
            fountain.writeTo(world, sparks, math::Vec3{0.0F, 2.0F, 10.0F});
        }

        report("3D emitter of " + std::to_string(fountain.getCount()) + " particles, sorted into a batch", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - written).count() / kFrames, kFrames);
    }

    static bool runLua(lua_State* L, const char* source) {
        if (luaL_dostring(L, source) == LUA_OK) {
            return true;
        }

        std::fprintf(stderr, "%s\n", lua_tostring(L, -1));
        lua_pop(L, 1);
        return false;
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
        if (!runLua(L, setup)) {
            return;
        }

        const auto start = std::chrono::steady_clock::now();

        if (!runLua(L, "for frame = 1, 240 do benchmarkFrame() end")) {
            return;
        }

        report("500 emitters of about 60 particles updated from Lua", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count() / kFrames, kFrames);
        (void)runLua(L, "benchmarkEmitters = nil collectgarbage()");
    }
};

} // namespace haylen::bench

int main(int argc, char** argv) {
    return haylen::bench::BenchmarkGpu::run(argc, argv, &haylen::bench::ParticleBenchmark::run);
}
