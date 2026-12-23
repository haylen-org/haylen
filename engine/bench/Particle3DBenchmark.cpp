#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the particle emitters of 3D on the CPU: the update of one large emitter and of many small ones, and the particles of the large one sorted from the farthest to the nearest into the batch of a mesh instance.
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

    // Five hundred small fountains, as a scene full of sparks and smoke holds, each updated by a call of its own.
    static void measureEmitters3D() {
        std::vector<particles3d::Emitter3D> emitters;
        for (int index = 0; index < 500; ++index) {
            emitters.emplace_back(particles3d::Emitter3D::Options{.maxParticles = 128, .rate = 60.0F, .shape = particles3d::Emitter3D::Shape::Sphere, .lifetime = {1.0F, 2.0F}, .speed = {0.5F, 1.5F}, .startSize = {0.05F, 0.1F}, .endSize = {0.0F, 0.0F}});
        }

        // clang-format off
        const auto update = [&emitters] {
            for (particles3d::Emitter3D& emitter : emitters) {
                emitter.update(kStep);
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
