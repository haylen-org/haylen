#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the particle emitters of 3D on the CPU: the update of one large emitter on one thread and on the workers of the job system, the update of many small ones, and the particles of the large one sorted from the farthest to the nearest into the copies that a render world draws.
class Particle3DBenchmark final {
  public:
    static int run() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-particle3d-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Particle 3D Benchmark", "identifier": "com.haylen.app.particle3dbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("particle3d-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        BenchmarkTable::printTitles("Scene");
        measureEmitter3D(engine);
        measureEmitters3D();
        engine.stop();
        return 0;
    }

  private:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kFrames = 240;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // An emitter of 3D that keeps about 50 thousand particles alive in a fountain, updated on the CPU and written into the copies of its batch, sorted from the farthest to the nearest for an eye as blended particles draw.
    static void measureEmitter3D(core::Engine& engine) {
        const std::shared_ptr<particles3d::Emitter3D> fountain = engine.getService<particles3d::Particles3DPlugin>().makeEmitter({.rate = 25000.0F, .maxParticles = 60000, .lifetime = {1.5F, 2.5F}, .speed = {2.0F, 5.0F}, .spread = 1.0F, .gravity = {0.0F, -9.81F, 0.0F}, .damping = 0.2F, .startSize = {0.05F, 0.1F}, .endSize = {0.01F, 0.02F}, .spin = {-1.0F, 1.0F}, .shape = particles3d::EmitterConfig3D::Shape::Cone, .shapeSize = {0.2F, 0.0F, 0.0F}});
        for (int frame = 0; frame < 180; ++frame) {
            fountain->update(kStep);
        }

        const std::string subject = "3D emitter of " + std::to_string(fountain->getCount()) + " particles, ";
        BenchmarkTable::measureCold(subject + "update", kFrames, [&fountain] { fountain->update(kStep); });
        BenchmarkTable::measureCold(subject + "update on the workers", kFrames, [&fountain, &engine] { fountain->update(kStep, engine.getJobs()); });

        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        world->addPart(fountain);
        const graphics3d::Camera3D camera;
        // clang-format off
        const auto write = [&world, &camera] {
            world->seeParts({.world = world, .camera = camera, .viewer = {0.0F, 2.0F, 10.0F}});
            world->prepareParts();
        };
        // clang-format on
        BenchmarkTable::measureCold(subject + "sorted into a batch", kFrames, write);
    }

    // Five hundred small fountains, as a scene full of sparks and smoke holds, each updated by a call of its own.
    static void measureEmitters3D() {
        std::vector<std::unique_ptr<particles3d::Emitter3D>> emitters;
        for (int index = 0; index < 500; ++index) {
            emitters.push_back(std::make_unique<particles3d::Emitter3D>(particles3d::EmitterConfig3D{.rate = 60.0F, .maxParticles = 128, .lifetime = {1.0F, 2.0F}, .speed = {0.5F, 1.5F}, .startSize = {0.05F, 0.1F}, .endSize = {0.0F, 0.0F}, .shape = particles3d::EmitterConfig3D::Shape::Sphere}));
        }

        // clang-format off
        const auto update = [&emitters] {
            for (const std::unique_ptr<particles3d::Emitter3D>& emitter : emitters) {
                emitter->update(kStep);
            }
        };
        // clang-format on
        for (int frame = 0; frame < 120; ++frame) {
            update();
        }

        BenchmarkTable::measureCold("500 3D emitters of about 90 particles, update", kFrames, update);
    }
};

int BenchmarkProgram::run(int, char**) {
    return Particle3DBenchmark::run();
}

} // namespace haylen::bench
