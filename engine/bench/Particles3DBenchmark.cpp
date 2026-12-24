#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/Cloth3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/Fluid3D.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the particle emitters of 3D on the CPU: the update of one large emitter on one thread and on the workers of the job system, the update of many small ones, and the particles of the large one sorted from the farthest to the nearest into the copies that a render world draws. It also times the liquids and the cloths of a device without compute programs, which move on the workers.
class Particles3DBenchmark final {
  public:
    static int run() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-particles3d-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Particle 3D Benchmark", "identifier": "com.haylen.app.particle3dbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("particle3d-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        BenchmarkTable::printTitles("Scene");
        measureEmitter3D(engine);
        measureEmitters3D();
        measureFluids3D(engine);
        measureCloths3D(engine);
        engine.stop();
        return 0;
    }

  private:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kFrames = 240;
    static constexpr int kWarmupFrames = 30;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    // An emitter of 3D that keeps about 50 thousand particles alive in a fountain, updated on the CPU and written into the copies of its batch, sorted from the farthest to the nearest for an eye as blended particles draw.
    static void measureEmitter3D(core::Engine& engine) {
        const std::shared_ptr<particles3d::ParticleEmitter3D> fountain = engine.getService<particles3d::Particles3DPlugin>().makeEmitter({.rate = 25000.0F, .maxParticles = 60000, .lifetime = {1.5F, 2.5F}, .speed = {2.0F, 5.0F}, .spread = 1.0F, .gravity = {0.0F, -9.81F, 0.0F}, .damping = 0.2F, .startSize = {0.05F, 0.1F}, .endSize = {0.01F, 0.02F}, .spin = {-1.0F, 1.0F}, .shape = particles3d::EmitterConfig3D::Shape::Cone, .shapeSize = {0.2F, 0.0F, 0.0F}});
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
        std::vector<std::unique_ptr<particles3d::ParticleEmitter3D>> emitters;
        for (int index = 0; index < 500; ++index) {
            emitters.push_back(std::make_unique<particles3d::ParticleEmitter3D>(particles3d::EmitterConfig3D{.rate = 60.0F, .maxParticles = 128, .lifetime = {1.0F, 2.0F}, .speed = {0.5F, 1.5F}, .startSize = {0.05F, 0.1F}, .endSize = {0.0F, 0.0F}, .shape = particles3d::EmitterConfig3D::Shape::Sphere}));
        }

        // clang-format off
        const auto update = [&emitters] {
            for (const std::unique_ptr<particles3d::ParticleEmitter3D>& emitter : emitters) {
                emitter->update(kStep);
            }
        };
        // clang-format on
        for (int frame = 0; frame < 120; ++frame) {
            update();
        }

        BenchmarkTable::measureCold("500 3D emitters of about 90 particles, update", kFrames, update);
    }

    // Times updates that each belong to a frame, which takes the vertices that the update uploads, without the time of the frame itself.
    static void measureUpdates(core::Engine& engine, std::string_view name, const std::function<void()>& update) {
        for (int frame = 0; frame < kWarmupFrames; ++frame) {
            update();
            engine.frame(kStep);
        }

        std::vector<double> milliseconds;
        for (int frame = 0; frame < kFrames; ++frame) {
            const auto began = std::chrono::steady_clock::now();
            update();
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
            engine.frame(kStep);
        }

        BenchmarkTable::addRow(name, milliseconds);
    }

    // A column of liquid that falls to one side of a tank, as a dam that breaks, with each of the two methods, whose updates move the particles and build the surface.
    static void measureFluids3D(core::Engine& engine) {
        for (const particles3d::Fluid3D::Method method : {particles3d::Fluid3D::Method::Sph, particles3d::Fluid3D::Method::Mpm}) {
            const particles3d::Fluid3D::Options options{.box = {{-1.0F, 0.0F, -0.5F}, {1.0F, 1.0F, 0.5F}}, .method = method, .simulation = particles3d::EmitterConfig3D::Simulation::Cpu};
            const std::shared_ptr<particles3d::Fluid3D> liquid = engine.getService<particles3d::Particles3DPlugin>().makeFluid(options);
            liquid->fill({{-1.0F, 0.0F, -0.5F}, {-0.2F, 0.8F, 0.5F}});
            const std::string name = "3D liquid of " + std::to_string(liquid->getCount()) + " particles, " + std::string(core::EnumNames<particles3d::Fluid3D::Method>::name(method)) + ", update on the workers";
            measureUpdates(engine, name, [&liquid] { liquid->update(kStep); });
        }
    }

    // A curtain that hangs from its top edge in a wind.
    static void measureCloths3D(core::Engine& engine) {
        const particles3d::Cloth3D::Options options{.pinnedBox = math::Box3D{{-1.0F, -0.01F, -1.01F}, {1.0F, 0.01F, -0.99F}}, .simulation = particles3d::EmitterConfig3D::Simulation::Cpu, .wind = {1.0F, 0.0F, 4.0F}};
        measureCloth3D(engine, {.size = {2.0F, 2.0F}, .widthSegments = 30, .depthSegments = 20, .tangents = false}, options);
        measureCloth3D(engine, {.size = {2.0F, 2.0F}, .widthSegments = 127, .depthSegments = 127, .tangents = false}, options);
    }

    static void measureCloth3D(core::Engine& engine, const graphics3d::Primitives3D::PlaneOptions& sheet, const particles3d::Cloth3D::Options& options) {
        const std::shared_ptr<particles3d::Cloth3D> curtain = engine.getService<particles3d::Particles3DPlugin>().makeCloth(graphics3d::Primitives3D::plane(sheet), options);
        measureUpdates(engine, "3D cloth of " + std::to_string(curtain->getPointCount()) + " points, update on the workers", [&curtain] { curtain->update(kStep); });
    }
};

int BenchmarkProgram::run(int, char**) {
    return Particles3DBenchmark::run();
}

} // namespace haylen::bench
