#include <lua.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <numbers>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkArguments.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkLua.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the physics of the engine on the CPU: the step of piles, stacks, joints and ragdolls of 2D on one thread and on the job system, a drum whose bodies never rest at steps of 60 and 30 Hz and at a step that varies, sleeping and sub-steps, fluids, queries, the bulk sync of transforms, the debug drawing and the events that reach Lua. The frames that draw go through the null device of the headless platform or offscreen through the device that `--graphics-api` names, which adds the whole frame and the time of the GPU to their rows.
//
// Any of the options `--bodies`, `--threads` and `--parallel-bodies` runs the drum alone, with lists of the counts of its bodies and threads and with the count of awake bodies from which a world uses its threads, to find the values that a machine steps fastest with.
class Physics2DBenchmark final {
  public:
    static constexpr std::string_view kBodiesOption = "--bodies";
    static constexpr std::string_view kThreadsOption = "--threads";
    static constexpr std::string_view kParallelBodiesOption = "--parallel-bodies";
    static constexpr std::array<std::string_view, 3> kOptions{kBodiesOption, kThreadsOption, kParallelBodiesOption};

    static int run(BenchmarkGpu& gpu, const BenchmarkArguments& arguments) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-physics2d-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Physics Benchmark", "identifier": "com.haylen.app.physicsbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("physics-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });
        core::JobSystem& jobs = engine.getJobs();
        const std::shared_ptr<physics2d::Backend2D> backend = engine.getService<physics2d::Physics2DPlugin>().getBackends().getSelected();

        gpu.printDevice(engine);
        std::printf("Workers of the job system: %zu\n", jobs.getWorkerCount());

        const DrumOptions drum{.bodies = arguments.getCounts(kBodiesOption, {2500}), .threads = arguments.getCounts(kThreadsOption, {1, 2, 3, 4}), .parallelBodies = arguments.getCount(kParallelBodiesOption, physics2d::box2d::Backend2D::kParallelBodies)};
        std::printf("Awake bodies from which the drum steps on its threads: %d\n", drum.parallelBodies);
        BenchmarkTable::printTitles("Scene", BenchmarkGpu::kColumns);
        if (std::ranges::any_of(kOptions, [&arguments](std::string_view option) { return arguments.find(option).has_value(); })) {
            measureDrums(jobs, drum);
            engine.stop();
            return 0;
        }

        for (const int threads : {1, 2, 4, 8}) {
            measurePile(backend, jobs, threads);
        }

        measureDrums(jobs, drum);
        measureSleeping(backend, jobs);

        for (const int threads : {1, 4}) {
            measurePyramid(backend, jobs, threads);
        }

        measureSubSteps(backend, jobs);
        measureChain(backend, jobs);
        measureRagdolls(backend, jobs);

        for (const std::size_t particles : {1800U, 4000U, 8000U}) {
            measureFluid(backend, jobs, particles);
        }

        measureQueries(backend);
        measureSync(backend);
        measureDebugDraw(engine, gpu);
        measureLuaEvents(engine);
        engine.stop();
        return 0;
    }

  private:
    // The counts of bodies and threads that the drum steps with, and the count of awake bodies from which its world uses its threads.
    struct DrumOptions {
        std::vector<int> bodies;
        std::vector<int> threads;
        int parallelBodies;
    };

    // The time between two steps of a world, in seconds, picked between its two bounds for each step.
    struct Rhythm {
        std::string_view name;
        float shortest;
        float longest;
    };

    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::array<Rhythm, 3> kRhythms{{{"60 Hz", 1.0F / 60.0F, 1.0F / 60.0F}, {"30 Hz", 1.0F / 30.0F, 1.0F / 30.0F}, {"a variable step", 1.0F / 120.0F, 1.0F / 30.0F}}};

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    [[nodiscard]] static std::string threadCount(int threads) {
        return std::to_string(threads) + (threads == 1 ? " thread" : " threads");
    }

    // Runs `warmup` steps, then times `steps` steps and reports the average.
    static void measureSteps(const std::string& name, physics2d::PhysicsWorld2D& world, int warmup, int steps) {
        for (int step = 0; step < warmup; ++step) {
            world.step(kStep);
        }

        std::vector<double> milliseconds;
        for (int step = 0; step < steps; ++step) {
            milliseconds.push_back(timeStep(world, kStep));
        }

        BenchmarkTable::addRow(name, milliseconds);
    }

    [[nodiscard]] static double timeStep(physics2d::PhysicsWorld2D& world, float seconds) {
        const auto start = std::chrono::steady_clock::now();
        world.step(seconds);
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    }

    // Each rhythm steps the same drum on every count of threads, and prints how much of the time of one thread the others save once one thread was measured.
    static void measureDrums(core::JobSystem& jobs, const DrumOptions& options) {
        const auto backend = std::make_shared<physics2d::box2d::Backend2D>(options.parallelBodies);
        for (const int bodies : options.bodies) {
            for (const Rhythm& rhythm : kRhythms) {
                std::optional<double> single;
                for (const int threads : options.threads) {
                    const std::string name = std::format("Drum of {} active boxes at {}, {}", bodies, rhythm.name, threadCount(threads));
                    const double average = measureDrum(backend, jobs, name, bodies, threads, rhythm);
                    if (threads == 1) {
                        single = average;
                    } else if (single) {
                        BenchmarkTable::printValue("Time saved against 1 thread", std::format("{:.1f}%", (1.0 - average / *single) * 100.0));
                    }
                }
            }
        }
    }

    // A square drum that turns half full of boxes, so its boxes tumble and hit each other in every step and none ever rests. Returns the average milliseconds of a step, which it times once the boxes fell onto the walls.
    static double measureDrum(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs, const std::string& name, int count, int threads, const Rhythm& rhythm) {
        constexpr float kSize = 20.0F;
        constexpr float kSpacing = kSize * 1.4F;
        const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(count))));
        const float width = static_cast<float>(columns) * kSpacing;
        physics2d::PhysicsWorld2D world({.threads = threads, .sleepEnabled = false}, backend, &jobs);
        addDrum(world, width);

        const std::shared_ptr<const physics2d::CollisionShape2D> box = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{kSize, kSize}});
        for (int index = 0; index < count; ++index) {
            const math::Vec2 cell{static_cast<float>(index % columns) + 0.5F, static_cast<float>(index / columns) + 0.5F};
            static_cast<void>(world.addBody({.shape = box, .position = {cell.x * kSpacing - width * 0.5F, cell.y * kSpacing - width * 0.5F}}));
        }

        math::Random random(11);
        for (float elapsed = 0.0F; elapsed < 3.0F;) {
            const float seconds = random.range(rhythm.shortest, rhythm.longest);
            world.step(seconds);
            elapsed += seconds;
        }

        constexpr int kSteps = 300;
        std::vector<double> milliseconds;
        for (int step = 0; step < kSteps; ++step) {
            milliseconds.push_back(timeStep(world, random.range(rhythm.shortest, rhythm.longest)));
        }

        BenchmarkTable::addRow(name, milliseconds);
        return std::accumulate(milliseconds.begin(), milliseconds.end(), 0.0) / static_cast<double>(kSteps);
    }

    // Four walls around a square of the width, as one kinematic body that makes a turn in 12 seconds.
    static void addDrum(physics2d::PhysicsWorld2D& world, float width) {
        constexpr float kWall = 100.0F;
        const float middle = (width + kWall) * 0.5F;
        const std::shared_ptr<const physics2d::CollisionShape2D> floor = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{width + kWall * 2.0F, kWall}});
        const std::shared_ptr<const physics2d::CollisionShape2D> side = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{kWall, width + kWall * 2.0F}});
        physics2d::CollisionShape2D::Compound walls;
        walls.children.push_back({.shape = floor, .position = {0.0F, middle}});
        walls.children.push_back({.shape = floor, .position = {0.0F, -middle}});
        walls.children.push_back({.shape = side, .position = {middle, 0.0F}});
        walls.children.push_back({.shape = side, .position = {-middle, 0.0F}});
        static_cast<void>(world.addBody({.type = physics2d::Body2D::Type::Kinematic, .shape = physics2d::CollisionShape2D::make(std::move(walls)), .angularVelocity = std::numbers::pi_v<float> / 6.0F}));
    }

    static void addPit(physics2d::PhysicsWorld2D& world, float width, float depth) {
        const std::shared_ptr<const physics2d::CollisionShape2D> wall = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{40.0F, depth}});
        physics2d::CollisionShape2D::Compound pit;
        pit.children.push_back({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{width, 40.0F}}), .position = {0.0F, 20.0F}});
        pit.children.push_back({.shape = wall, .position = {-width * 0.5F, -depth * 0.5F}});
        pit.children.push_back({.shape = wall, .position = {width * 0.5F, -depth * 0.5F}});
        static_cast<void>(world.addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(std::move(pit))}));
    }

    static std::vector<physics2d::Body2D> addBoxes(physics2d::PhysicsWorld2D& world, int count, float width, float size) {
        const std::shared_ptr<const physics2d::CollisionShape2D> box = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{size, size}});
        std::vector<physics2d::Body2D> bodies;
        const int columns = static_cast<int>(width / (size * 1.5F));
        for (int index = 0; index < count; ++index) {
            const float x = -width * 0.5F + size + static_cast<float>(index % columns) * size * 1.5F;
            const float y = -40.0F - static_cast<float>(index / columns) * size * 1.5F;
            bodies.push_back(world.addBody({.shape = box, .position = {x, y}}));
        }

        return bodies;
    }

    static void measurePile(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs, int threads) {
        physics2d::PhysicsWorld2D world({.threads = threads}, backend, &jobs);
        addPit(world, 2400.0F, 3000.0F);
        static_cast<void>(addBoxes(world, 4000, 2300.0F, 20.0F));
        measureSteps("Pile of 4000 boxes falling, " + threadCount(threads), world, 0, 240);
    }

    // A settled pile costs almost nothing while it sleeps, and the whole solve without sleeping.
    static void measureSleeping(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs) {
        for (const bool sleeping : {true, false}) {
            physics2d::PhysicsWorld2D world({.threads = 4, .sleepEnabled = sleeping}, backend, &jobs);
            addPit(world, 2400.0F, 3000.0F);
            static_cast<void>(addBoxes(world, 4000, 2300.0F, 20.0F));
            measureSteps(std::string("Pile of 4000 boxes at rest, sleeping ") + (sleeping ? "on" : "off"), world, 600, 120);
        }
    }

    static void buildPyramid(physics2d::PhysicsWorld2D& world, int rows) {
        addPit(world, 4000.0F, 100.0F);
        constexpr float kSize = 32.0F;
        const std::shared_ptr<const physics2d::CollisionShape2D> box = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{kSize, kSize}});
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < rows - row; ++column) {
                const float x = (static_cast<float>(column) - static_cast<float>(rows - row) * 0.5F) * (kSize + 0.5F);
                static_cast<void>(world.addBody({.shape = box, .position = {x, -kSize * 0.5F - static_cast<float>(row) * kSize}, .sleepEnabled = false}));
            }
        }
    }

    static void measurePyramid(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs, int threads) {
        physics2d::PhysicsWorld2D world({.threads = threads}, backend, &jobs);
        buildPyramid(world, 60);
        measureSteps("Pyramid of 60 rows (1830 boxes), " + threadCount(threads), world, 60, 240);
    }

    static void measureSubSteps(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs) {
        for (const int subSteps : {2, 4, 8}) {
            physics2d::PhysicsWorld2D world({.subSteps = subSteps, .threads = 4}, backend, &jobs);
            buildPyramid(world, 40);
            measureSteps("Pyramid of 40 rows, " + std::to_string(subSteps) + " sub-steps", world, 60, 240);
        }
    }

    static void measureChain(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs) {
        physics2d::PhysicsWorld2D world({.threads = 4}, backend, &jobs);
        physics2d::Body2D anchor = world.addBody({.type = physics2d::Body2D::Type::Static});
        physics2d::Body2D previous = anchor;
        constexpr int kLinks = 300;
        const std::shared_ptr<const physics2d::CollisionShape2D> capsule = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Capsule{{-6.0F, 0.0F}, {6.0F, 0.0F}, 2.0F});
        for (int link = 0; link < kLinks; ++link) {
            const physics2d::Body2D body = world.addBody({.shape = capsule, .position = {static_cast<float>(link) * 16.0F + 8.0F, 0.0F}});
            static_cast<void>(world.addJoint(physics2d::Joint2D::Type::Hinge, previous, body, {.point = {static_cast<float>(link) * 16.0F, 0.0F}}));
            previous = body;
        }

        const physics2d::Body2D ball = world.addBody({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Circle{20.0F}), .material = {.density = 20.0F}, .position = {static_cast<float>(kLinks) * 16.0F + 20.0F, 0.0F}});
        static_cast<void>(world.addJoint(physics2d::Joint2D::Type::Hinge, previous, ball, {.point = {static_cast<float>(kLinks) * 16.0F, 0.0F}}));
        measureSteps("Chain of 300 links with a heavy ball", world, 0, 240);
    }

    static void measureRagdolls(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs) {
        physics2d::PhysicsWorld2D world({.threads = 4}, backend, &jobs);
        physics2d::CollisionShape2D::Compound stairs;
        for (int step = 0; step < 10; ++step) {
            const float top = static_cast<float>(step) * 60.0F;
            stairs.children.push_back({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{120.0F, 1000.0F - top}}), .position = {static_cast<float>(step) * 120.0F + 60.0F, top + (1000.0F - top) * 0.5F}});
        }

        static_cast<void>(world.addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(std::move(stairs))}));

        std::vector<physics2d::Ragdoll2D> dolls;
        for (int index = 0; index < 20; ++index) {
            dolls.push_back(physics2d::Ragdoll2D::create(world, {.position = {60.0F + static_cast<float>(index % 5) * 30.0F, -200.0F - static_cast<float>(index / 5) * 260.0F}, .height = 200.0F, .filter = {.group = -1 - index}, .linearVelocity = {200.0F, 0.0F}}));
        }

        measureSteps("20 ragdolls tumbling down stairs", world, 0, 300);
    }

    // The fluid steps inside the world, so the time of the fluid pass comes from the fluid itself.
    static void measureFluid(const std::shared_ptr<physics2d::Backend2D>& backend, core::JobSystem& jobs, std::size_t particles) {
        physics2d::PhysicsWorld2D world({.threads = 4}, backend, &jobs);
        const std::shared_ptr<const physics2d::CollisionShape2D> wall = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{40.0F, 900.0F}});
        physics2d::CollisionShape2D::Compound tank;
        tank.children.push_back({.shape = wall, .position = {-660.0F, -50.0F}});
        tank.children.push_back({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{1360.0F, 40.0F}}), .position = {0.0F, 400.0F}});
        tank.children.push_back({.shape = wall, .position = {660.0F, -50.0F}});
        static_cast<void>(world.addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(std::move(tank))}));

        const std::shared_ptr<const physics2d::CollisionShape2D> crate = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{70.0F, 50.0F}});
        for (int index = 0; index < 6; ++index) {
            static_cast<void>(world.addBody({.shape = crate, .material = {.density = 0.5F}, .position = {-300.0F + static_cast<float>(index) * 120.0F, -400.0F}}));
        }

        physics2d::Fluid2D fluid(world, {.radius = 6.0F, .smoothingRadius = 22.0F, .maxParticles = particles});
        static_cast<void>(fluid.fill({-620.0F, -480.0F, 1240.0F, 860.0F}));

        std::vector<double> milliseconds;
        std::vector<double> passes;
        constexpr int kSteps = 240;
        for (int step = 0; step < kSteps; ++step) {
            const auto start = std::chrono::steady_clock::now();
            world.step(kStep);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            passes.push_back(fluid.getStepTime() * 1000.0);
        }

        const std::string name = "Fluid of " + std::to_string(fluid.getCount()) + " particles";
        BenchmarkTable::addRow(name + ", fluid pass", passes);
        BenchmarkTable::addRow(name + ", whole step", milliseconds);
    }

    static void measureQueries(const std::shared_ptr<physics2d::Backend2D>& backend) {
        physics2d::PhysicsWorld2D world({}, backend);
        addPit(world, 2400.0F, 3000.0F);
        static_cast<void>(addBoxes(world, 2000, 2300.0F, 24.0F));

        for (int step = 0; step < 300; ++step) {
            world.step(kStep);
        }

        math::Random random(7);
        std::vector<math::Vec2> points;
        for (int index = 0; index < 10000; ++index) {
            points.emplace_back(random.range(-1150.0F, 1150.0F), random.range(-800.0F, 0.0F));
        }

        int hits = 0;
        std::vector<physics2d::Body2D> bodies;
        std::size_t found = 0;
        // clang-format off
        BenchmarkTable::measureCold("10000 ray casts through a pile of 2000 boxes", 1, [&world, &points, &hits] {
            for (const math::Vec2 point : points) {
                hits += world.raycast({.origin = point, .direction = {0.0F, 1.0F}, .length = 600.0F}) ? 1 : 0;
            }
        });
        BenchmarkTable::measureCold("10000 circle queries in a pile of 2000 boxes", 1, [&world, &points, &bodies, &found] {
            for (const math::Vec2 point : points) {
                world.queryCircle({.center = point, .radius = 40.0F}, bodies);
                found += bodies.size();
            }
        });
        // clang-format on
        BenchmarkTable::printValue("Hits and bodies found", std::format("{} and {}", hits, found));
    }

    static void measureSync(const std::shared_ptr<physics2d::Backend2D>& backend) {
        for (const bool blended : {false, true}) {
            physics2d::PhysicsWorld2D world({.interpolate = blended}, backend);
            addPit(world, 2400.0F, 3000.0F);
            const std::vector<physics2d::Body2D> bodies = addBoxes(world, 5000, 2300.0F, 16.0F);
            world.step(kStep);
            std::vector<float> values(bodies.size() * 3);
            const std::optional<float> blend = blended ? std::optional(0.5F) : std::nullopt;
            BenchmarkTable::measureCold(std::string("Read the transforms of 5000 bodies") + (blended ? ", interpolated" : ""), 200, [&world, &bodies, &values, blend] { world.readTransforms(bodies, values, blend); });
        }
    }

    static void measureDebugDraw(core::Engine& engine, BenchmarkGpu& gpu) {
        physics2d::PhysicsWorld2D world({}, engine.getService<physics2d::Physics2DPlugin>().getBackends().getSelected());
        addPit(world, 2400.0F, 3000.0F);
        static_cast<void>(addBoxes(world, 2000, 2300.0F, 24.0F));
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        const graphics2d::Camera2D camera;
        constexpr int kRuns = 60;
        std::vector<double> milliseconds;
        gpu.resetFrames();

        for (int run = 0; run < kRuns; ++run) {
            const auto began = std::chrono::steady_clock::now();
            engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
            renderer.beginWorld(camera);
            const auto start = std::chrono::steady_clock::now();
            graphics2d::DebugDraw2D drawing(renderer, *engine.getService<text::FontLibrary>().getDefaultFamily(), {});
            world.debugDraw(drawing.getClient());
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            engine.getFrameComposer().endFrame(engine.getWindow().isTransparent());
            gpu.addFrame(engine, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        }

        BenchmarkTable::addRow("Debug drawing of 2000 boxes", milliseconds, gpu.getColumns());
    }

    // Steps a pile from Lua with and without the hit and contact callbacks set, which is what reaches scripts.
    static void measureLuaEvents(core::Engine& engine) {
        lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
        // clang-format off
        const char* setup = R"(
            local nodes = require('haylen.nodes')
            local physics2d = require('haylen.physics2d')
            benchmarkPlaces = {}
            function benchmarkPile()
                local place = nodes.newWorld()
                benchmarkPlaces[#benchmarkPlaces + 1] = place
                local world = physics2d.world(place, {threads = 1})
                local wall = physics2d.newBox({40, 3000})
                world:addBody({type = 'static', shape = physics2d.newCompound({
                    {shape = physics2d.newBox({2400, 40}), position = {0, 20}},
                    {shape = wall, position = {-1200, -1500}},
                    {shape = wall, position = {1200, -1500}},
                })})
                local box = physics2d.newBox({24, 24})
                for index = 0, 1999 do
                    world:addBody({shape = box, position = {-1140 + (index % 63) * 36, -40 - (index // 63) * 36}})
                end
                return world
            end
            benchmarkEvents = 0
            quietWorld = benchmarkPile()
            busyWorld = benchmarkPile()
            busyWorld:on('hit', function() benchmarkEvents = benchmarkEvents + 1 end)
            busyWorld:on('contactBegin', function() benchmarkEvents = benchmarkEvents + 1 end)
        )";
        // clang-format on
        if (!BenchmarkLua::run(L, setup)) {
            return;
        }

        for (const std::string world : {"quietWorld", "busyWorld"}) {
            const std::string step = "function benchmarkStep() " + world + ":step(1 / 60) end";
            if (!BenchmarkLua::run(L, step.c_str())) {
                return;
            }

            const std::string_view name = world == "busyWorld" ? "Pile of 2000 boxes stepped from Lua with callbacks" : "Pile of 2000 boxes stepped from Lua";
            if (!BenchmarkLua::measureFrames(L, name, "benchmarkStep", 240)) {
                return;
            }
        }

        lua_getglobal(L, "benchmarkEvents");
        BenchmarkTable::printValue("Events that reached Lua", std::format("{:.0f}", lua_tonumber(L, -1)));
        lua_pop(L, 1);
        static_cast<void>(BenchmarkLua::run(L, "for _, place in ipairs(benchmarkPlaces) do place:destroy() end quietWorld, busyWorld, benchmarkStep, benchmarkPlaces = nil, nil, nil, nil collectgarbage()"));
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, Physics2DBenchmark::kOptions, &Physics2DBenchmark::run);
}

} // namespace haylen::bench
