#include <lua.hpp>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/DebugDraw2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/World2D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Hearing3D.hpp"
#include "haylen/3d/physics/Joint.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/Sight3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkGpu.hpp"
#include "support/BenchmarkTable.hpp"
#include "support/BenchmarkLua.hpp"
#include "support/BenchmarkProgram.hpp"

namespace haylen::bench {

// Times the physics of the engine on the CPU: the step of piles, stacks, joints and ragdolls in 2D and of piles and chains in 3D on one thread and on the job system, sleeping and sub-steps, fluids, queries, the bulk sync of transforms, the debug drawing and the events that reach Lua. The frames that draw go through the null device of the headless platform or offscreen through the device that `--graphics-api` names, which adds the whole frame and the time of the GPU to their rows.
class PhysicsBenchmark final {
  public:
    static int run(BenchmarkGpu& gpu) {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-physics-benchmark");
        gpu.install(app.getDevice());
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Physics Benchmark", "identifier": "com.haylen.app.physicsbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("physics-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });
        core::JobSystem& jobs = engine.getJobs();
        physics2d::Backend2D& backend = engine.getService<physics2d::Physics2DPlugin>().getBackends().getSelected();

        gpu.printDevice(engine);
        std::printf("Workers of the job system: %zu\n", jobs.getWorkerCount());
        BenchmarkTable::printTitles("Scene", BenchmarkGpu::kColumns);

        for (const int threads : {1, 2, 4, 8}) {
            measurePile(backend, jobs, threads);
        }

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

        physics3d::Physics3DPlugin& physics3d = engine.getService<physics3d::Physics3DPlugin>();
        const std::shared_ptr<nodes::World> nodesWorld = engine.getService<nodes::NodesPlugin>().createWorld();
        for (const int threads : {1, 4}) {
            measurePile3D(physics3d, *nodesWorld, threads);
        }

        measureRoomyPile3D(physics3d, *nodesWorld);
        measureChain3D(physics3d, *nodesWorld);
        measureSync3D(physics3d, *nodesWorld);
        measureQueries3D(physics3d, *nodesWorld);
        measureSenses3D(physics3d, *nodesWorld);
        measureEvents3D(physics3d, *nodesWorld);
        measureQueries(backend);
        measureSync(backend);
        measureDebugDraw(engine, gpu);
        measureLuaEvents(engine);
        measureLuaHandOver3D(engine);
        engine.stop();
        return 0;
    }

  private:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] static std::vector<std::uint8_t> bytes(std::string_view text) {
        return {text.begin(), text.end()};
    }

    [[nodiscard]] static std::string threadCount(int threads) {
        return std::to_string(threads) + (threads == 1 ? " thread" : " threads");
    }

    // Runs `warmup` steps, then times `steps` steps and reports the average.
    static void measureSteps(const std::string& name, physics2d::World2D& world, int warmup, int steps) {
        for (int step = 0; step < warmup; ++step) {
            world.step(kStep);
        }

        std::vector<double> milliseconds;
        for (int step = 0; step < steps; ++step) {
            const auto start = std::chrono::steady_clock::now();
            world.step(kStep);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        BenchmarkTable::addRow(name, milliseconds);
    }

    static void addPit(physics2d::World2D& world, float width, float depth) {
        const std::shared_ptr<const physics2d::CollisionShape2D> wall = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{40.0F, depth}});
        physics2d::CollisionShape2D::Compound pit;
        pit.children.push_back({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{width, 40.0F}}), .position = {0.0F, 20.0F}});
        pit.children.push_back({.shape = wall, .position = {-width * 0.5F, -depth * 0.5F}});
        pit.children.push_back({.shape = wall, .position = {width * 0.5F, -depth * 0.5F}});
        (void)world.addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(std::move(pit))});
    }

    static std::vector<physics2d::Body2D> addBoxes(physics2d::World2D& world, int count, float width, float size) {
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

    static void measurePile(physics2d::Backend2D& backend, core::JobSystem& jobs, int threads) {
        physics2d::World2D world({.threads = threads}, backend, &jobs);
        addPit(world, 2400.0F, 3000.0F);
        (void)addBoxes(world, 4000, 2300.0F, 20.0F);
        measureSteps("Pile of 4000 boxes falling, " + threadCount(threads), world, 0, 240);
    }

    // Runs `warmup` steps of a 3D world, then times `steps` steps and reports the average.
    static void measureSteps3D(const std::string& name, physics3d::World& world, int warmup, int steps) {
        for (int step = 0; step < warmup; ++step) {
            world.step(kStep);
        }

        std::vector<double> milliseconds;
        for (int step = 0; step < steps; ++step) {
            const auto start = std::chrono::steady_clock::now();
            world.step(kStep);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }

        BenchmarkTable::addRow(name, milliseconds);
    }

    // Drops boxes of half a meter into a pit of 30 meters, in a grid of columns.
    static std::vector<physics3d::Body> addPile3D(physics3d::Physics3DPlugin& physics3d, physics3d::World& world, int count) {
        const std::shared_ptr<const physics3d::CollisionShape3D> floor = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {30.0F, 1.0F, 30.0F}}});
        const std::shared_ptr<const physics3d::CollisionShape3D> wall = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {1.0F, 20.0F, 30.0F}}});
        const std::shared_ptr<const physics3d::CollisionShape3D> crate = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.5F, 0.5F, 0.5F}}});
        world.addBody({.type = physics3d::Body::Type::Static, .shape = floor, .position = {0.0F, -0.5F, 0.0F}});
        world.addBody({.type = physics3d::Body::Type::Static, .shape = wall, .position = {-15.0F, 10.0F, 0.0F}});
        world.addBody({.type = physics3d::Body::Type::Static, .shape = wall, .position = {15.0F, 10.0F, 0.0F}});
        std::vector<physics3d::Body> bodies;
        bodies.reserve(static_cast<std::size_t>(count));
        for (int index = 0; index < count; ++index) {
            const math::Vec3 position{static_cast<float>(index % 20) * 0.9F - 9.0F, 1.0F + static_cast<float>(index / 400) * 0.9F, static_cast<float>((index / 20) % 20) * 0.9F - 9.0F};
            bodies.push_back(world.addBody({.shape = crate, .position = position}));
        }

        return bodies;
    }

    static void measurePile3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld, int threads) {
        physics3d::WorldSettings settings = physics3d.getDefaultSettings();
        settings.threads = threads;
        const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, settings);
        static_cast<void>(addPile3D(physics3d, *world, 4000));
        measureSteps3D("3D pile of 4000 boxes falling, " + threadCount(threads), *world, 0, 240);
    }

    // The same pile in a world with room for 65536 contacts, as a bin of thousands of toys asks for, whose steps lay out a contact of the largest kind for each of them.
    static void measureRoomyPile3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        physics3d::WorldSettings settings = physics3d.getDefaultSettings();
        settings.threads = 1;
        settings.maxBodyPairs = 131072;
        settings.maxContactConstraints = 65536;
        const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, settings);
        static_cast<void>(addPile3D(physics3d, *world, 4000));
        measureSteps3D("3D pile of 4000 boxes falling, 1 thread, room for 65536 contacts", *world, 0, 240);
    }

    // A chain of 100 links on point joints that hangs from the world and swings.
    static void measureChain3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
        const std::shared_ptr<const physics3d::CollisionShape3D> link = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Capsule{.height = 0.6F, .radius = 0.1F}});
        std::optional<physics3d::Body> previous;
        for (int index = 0; index < 100; ++index) {
            const float x = static_cast<float>(index) * 0.5F;
            const physics3d::Body body = world->addBody({.shape = link, .position = {x, 20.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi * 0.5F)});
            world->addJoint(physics3d::Joint::Type::Point, body, previous, {.point = {x - 0.25F, 20.0F, 0.0F}});
            previous = body;
        }

        measureSteps3D("3D chain of 100 links on point joints", *world, 0, 240);
    }

    static void measureSync3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        for (const bool blended : {false, true}) {
            physics3d::WorldSettings settings = physics3d.getDefaultSettings();
            settings.interpolate = blended;
            const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, settings);
            const std::vector<physics3d::Body> bodies = addPile3D(physics3d, *world, 5000);
            world->step(kStep);
            std::vector<float> values(bodies.size() * physics3d::World::kTransformFloats);
            const std::optional<float> blend = blended ? std::optional(0.5F) : std::nullopt;
            BenchmarkTable::measureCold(std::string("Read the transforms of 5000 3D bodies") + (blended ? ", interpolated" : ""), 200, [&world, &bodies, &values, blend] { world->readTransforms(bodies, values, blend); });
        }
    }

    // A thousand guards stand in a grid among a hundred players and look with sights of 12 meters, and listen to a noise of each player, which the world steps with and without the senses.
    static void measureSenses3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        for (const bool sensing : {false, true}) {
            const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
            const std::shared_ptr<const physics3d::CollisionShape3D> guardShape = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.6F, 1.8F, 0.6F}}});
            physics3d::Senses3D senses(*world);
            std::vector<std::unique_ptr<physics3d::Sight3D>> sights;
            std::vector<std::unique_ptr<physics3d::Hearing3D>> hearings;
            for (int index = 0; index < 1000; ++index) {
                const math::Vec3 position{static_cast<float>(index % 40) * 3.0F, 0.9F, static_cast<float>(index / 40) * 3.0F};
                const physics3d::Body guard = world->addBody({.type = physics3d::Body::Type::Kinematic, .shape = guardShape, .position = position, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.7F)});
                if (sensing) {
                    sights.push_back(std::make_unique<physics3d::Sight3D>(senses, physics3d::Sight3D::Options{.body = guard, .range = 12.0F, .mask = 2}));
                    hearings.push_back(std::make_unique<physics3d::Hearing3D>(senses, physics3d::Hearing3D::Options{.body = guard, .range = 20.0F}));
                }
            }

            std::vector<physics3d::Body> players;
            for (int index = 0; index < 100; ++index) {
                const math::Vec3 position{static_cast<float>(index % 10) * 12.0F + 1.5F, 0.9F, static_cast<float>(index / 10) * 7.5F + 1.5F};
                players.push_back(world->addBody({.type = physics3d::Body::Type::Kinematic, .shape = guardShape, .position = position, .filter = {.category = 2}}));
            }

            if (sensing) {
                // clang-format off
                world->addStepHook(physics3d::World::StepPhase::Before, [&players, &senses](float) {
                    for (const physics3d::Body& player : players) {
                        senses.reportNoise({.position = player.getPosition(), .range = 8.0F, .loudness = 1.0F, .source = player, .team = std::nullopt});
                    }
                });
                // clang-format on
            }
            measureSteps3D(sensing ? "1000 3D guards that see and hear 100 players" : "1000 3D guards among 100 players without senses", *world, 10, 120);
        }
    }

    // Rays, spheres, moving shapes and a batch on the workers meet a settled pile of 2000 crates, from the same random points.
    static void measureQueries3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
        static_cast<void>(addPile3D(physics3d, *world, 2000));
        for (int step = 0; step < 300; ++step) {
            world->step(kStep);
        }

        constexpr std::size_t kCount = 10000;
        math::Random random(7);
        physics3d::RayBatch3D batch;
        batch.resize(kCount);
        for (std::size_t index = 0; index < kCount; ++index) {
            batch.setRay(index, {.origin = {random.range(-14.0F, 14.0F), 12.0F, random.range(-14.0F, 14.0F)}, .direction = {0.0F, -1.0F, 0.0F}, .length = 20.0F});
        }

        const std::shared_ptr<const physics3d::CollisionShape3D> probe = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Sphere{.radius = 0.3F}});
        std::vector<physics3d::Body> bodies;
        int hits = 0;
        std::size_t found = 0;
        // clang-format off
        BenchmarkTable::measureCold("10000 3D ray casts through a pile of 2000 crates", 1, [&world, &batch, &hits] {
            for (std::size_t index = 0; index < kCount; ++index) {
                hits += world->raycast(batch.getRay(index)) ? 1 : 0;
            }
        });
        BenchmarkTable::measureCold("10000 3D sphere queries in a pile of 2000 crates", 1, [&world, &batch, &bodies, &found] {
            for (std::size_t index = 0; index < kCount; ++index) {
                world->querySphere({.center = batch.getRay(index).at(10.0F), .radius = 1.0F}, bodies);
                found += bodies.size();
            }
        });
        BenchmarkTable::measureCold("10000 3D sphere casts through a pile of 2000 crates", 1, [&world, &batch, &probe, &hits] {
            for (std::size_t index = 0; index < kCount; ++index) {
                hits += world->castShape(*probe, {.position = batch.getRay(index).origin}, {0.0F, -20.0F, 0.0F}) ? 1 : 0;
            }
        });
        // clang-format on
        BenchmarkTable::measureCold("A batch of 10000 3D rays on the workers", 1, [&world, &batch] { world->raycastBatch(batch); });
        BenchmarkTable::printValue("3D hits and bodies found", std::format("{} and {}", hits, found));
    }

    // The pile of crates steps with the events of every contact reported, then inside a wind field that acts on every crate before each step.
    static void measureEvents3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        physics3d::WorldSettings settings = physics3d.getDefaultSettings();
        settings.sleepEnabled = false;
        const std::shared_ptr<physics3d::World> world = physics3d.createWorld(nodesWorld, settings);
        for (const physics3d::Body& body : addPile3D(physics3d, *world, 2000)) {
            physics3d::Body crate = body;
            crate.setEvents({.persist = true, .hit = true});
        }

        measureSteps3D("3D pile of 2000 crates reporting every contact", *world, 120, 120);
        const physics3d::ForceField3D wind(*world, {.kind = physics3d::ForceField3D::Kind::Wind, .size = {30.0F, 40.0F, 30.0F}, .strength = 2.0F, .direction = {1.0F, 0.0F, 0.0F}});
        measureSteps3D("3D pile of 2000 crates in a wind field", *world, 0, 120);
    }

    // A settled pile costs almost nothing while it sleeps, and the whole solve without sleeping.
    static void measureSleeping(physics2d::Backend2D& backend, core::JobSystem& jobs) {
        for (const bool sleeping : {true, false}) {
            physics2d::World2D world({.threads = 4, .sleepEnabled = sleeping}, backend, &jobs);
            addPit(world, 2400.0F, 3000.0F);
            (void)addBoxes(world, 4000, 2300.0F, 20.0F);
            measureSteps(std::string("Pile of 4000 boxes at rest, sleeping ") + (sleeping ? "on" : "off"), world, 600, 120);
        }
    }

    static void buildPyramid(physics2d::World2D& world, int rows) {
        addPit(world, 4000.0F, 100.0F);
        constexpr float kSize = 32.0F;
        const std::shared_ptr<const physics2d::CollisionShape2D> box = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{kSize, kSize}});
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < rows - row; ++column) {
                const float x = (static_cast<float>(column) - static_cast<float>(rows - row) * 0.5F) * (kSize + 0.5F);
                (void)world.addBody({.shape = box, .position = {x, -kSize * 0.5F - static_cast<float>(row) * kSize}, .sleepEnabled = false});
            }
        }
    }

    static void measurePyramid(physics2d::Backend2D& backend, core::JobSystem& jobs, int threads) {
        physics2d::World2D world({.threads = threads}, backend, &jobs);
        buildPyramid(world, 60);
        measureSteps("Pyramid of 60 rows (1830 boxes), " + threadCount(threads), world, 60, 240);
    }

    static void measureSubSteps(physics2d::Backend2D& backend, core::JobSystem& jobs) {
        for (const int subSteps : {2, 4, 8}) {
            physics2d::World2D world({.subSteps = subSteps, .threads = 4}, backend, &jobs);
            buildPyramid(world, 40);
            measureSteps("Pyramid of 40 rows, " + std::to_string(subSteps) + " sub-steps", world, 60, 240);
        }
    }

    static void measureChain(physics2d::Backend2D& backend, core::JobSystem& jobs) {
        physics2d::World2D world({.threads = 4}, backend, &jobs);
        physics2d::Body2D anchor = world.addBody({.type = physics2d::Body2D::Type::Static});
        physics2d::Body2D previous = anchor;
        constexpr int kLinks = 300;
        const std::shared_ptr<const physics2d::CollisionShape2D> capsule = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Capsule{{-6.0F, 0.0F}, {6.0F, 0.0F}, 2.0F});
        for (int link = 0; link < kLinks; ++link) {
            const physics2d::Body2D body = world.addBody({.shape = capsule, .position = {static_cast<float>(link) * 16.0F + 8.0F, 0.0F}});
            (void)world.addJoint(physics2d::Joint2D::Type::Hinge, previous, body, {.point = {static_cast<float>(link) * 16.0F, 0.0F}});
            previous = body;
        }

        const physics2d::Body2D ball = world.addBody({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Circle{20.0F}), .material = {.density = 20.0F}, .position = {static_cast<float>(kLinks) * 16.0F + 20.0F, 0.0F}});
        (void)world.addJoint(physics2d::Joint2D::Type::Hinge, previous, ball, {.point = {static_cast<float>(kLinks) * 16.0F, 0.0F}});
        measureSteps("Chain of 300 links with a heavy ball", world, 0, 240);
    }

    static void measureRagdolls(physics2d::Backend2D& backend, core::JobSystem& jobs) {
        physics2d::World2D world({.threads = 4}, backend, &jobs);
        physics2d::CollisionShape2D::Compound stairs;
        for (int step = 0; step < 10; ++step) {
            const float top = static_cast<float>(step) * 60.0F;
            stairs.children.push_back({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{120.0F, 1000.0F - top}}), .position = {static_cast<float>(step) * 120.0F + 60.0F, top + (1000.0F - top) * 0.5F}});
        }

        (void)world.addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(std::move(stairs))});

        std::vector<physics2d::Ragdoll2D> dolls;
        for (int index = 0; index < 20; ++index) {
            dolls.push_back(physics2d::Ragdoll2D::create(world, {.position = {60.0F + static_cast<float>(index % 5) * 30.0F, -200.0F - static_cast<float>(index / 5) * 260.0F}, .height = 200.0F, .filter = {.group = -1 - index}, .linearVelocity = {200.0F, 0.0F}}));
        }

        measureSteps("20 ragdolls tumbling down stairs", world, 0, 300);
    }

    // The fluid steps inside the world, so the time of the fluid pass comes from the fluid itself.
    static void measureFluid(physics2d::Backend2D& backend, core::JobSystem& jobs, std::size_t particles) {
        physics2d::World2D world({.threads = 4}, backend, &jobs);
        const std::shared_ptr<const physics2d::CollisionShape2D> wall = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{40.0F, 900.0F}});
        physics2d::CollisionShape2D::Compound tank;
        tank.children.push_back({.shape = wall, .position = {-660.0F, -50.0F}});
        tank.children.push_back({.shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{1360.0F, 40.0F}}), .position = {0.0F, 400.0F}});
        tank.children.push_back({.shape = wall, .position = {660.0F, -50.0F}});
        (void)world.addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(std::move(tank))});

        const std::shared_ptr<const physics2d::CollisionShape2D> crate = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{{70.0F, 50.0F}});
        for (int index = 0; index < 6; ++index) {
            (void)world.addBody({.shape = crate, .material = {.density = 0.5F}, .position = {-300.0F + static_cast<float>(index) * 120.0F, -400.0F}});
        }

        physics2d::Fluid2D fluid(world, {.radius = 6.0F, .smoothingRadius = 22.0F, .maxParticles = particles});
        (void)fluid.fill({-620.0F, -480.0F, 1240.0F, 860.0F});

        std::vector<double> milliseconds;
        std::vector<double> passes;
        constexpr int kSteps = 240;
        for (int step = 0; step < kSteps; ++step) {
            const auto start = std::chrono::steady_clock::now();
            world.step(kStep);
            milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
            passes.push_back(fluid.getStepMilliseconds());
        }

        const std::string name = "Fluid of " + std::to_string(fluid.size()) + " particles";
        BenchmarkTable::addRow(name + ", fluid pass", passes);
        BenchmarkTable::addRow(name + ", whole step", milliseconds);
    }

    static void measureQueries(physics2d::Backend2D& backend) {
        physics2d::World2D world({}, backend);
        addPit(world, 2400.0F, 3000.0F);
        (void)addBoxes(world, 2000, 2300.0F, 24.0F);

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

    static void measureSync(physics2d::Backend2D& backend) {
        for (const bool blended : {false, true}) {
            physics2d::World2D world({.interpolate = blended}, backend);
            addPit(world, 2400.0F, 3000.0F);
            const std::vector<physics2d::Body2D> bodies = addBoxes(world, 5000, 2300.0F, 16.0F);
            world.step(kStep);
            std::vector<float> values(bodies.size() * 3);
            const std::optional<float> blend = blended ? std::optional(0.5F) : std::nullopt;
            BenchmarkTable::measureCold(std::string("Read the transforms of 5000 bodies") + (blended ? ", interpolated" : ""), 200, [&world, &bodies, &values, blend] { world.readTransforms(bodies, values, blend); });
        }
    }

    static void measureDebugDraw(core::Engine& engine, BenchmarkGpu& gpu) {
        physics2d::World2D world({}, engine.getService<physics2d::Physics2DPlugin>().getBackends().getSelected());
        addPit(world, 2400.0F, 3000.0F);
        (void)addBoxes(world, 2000, 2300.0F, 24.0F);
        graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
        const graphics2d::Camera camera;
        constexpr int kRuns = 60;
        std::vector<double> milliseconds;
        gpu.resetFrames();

        for (int run = 0; run < kRuns; ++run) {
            const auto began = std::chrono::steady_clock::now();
            engine.getFrameComposer().beginFrame(engine.getService<graphics::Viewport>(), math::Color::black());
            renderer.beginWorld(camera);
            const auto start = std::chrono::steady_clock::now();
            graphics2d::DebugDraw2D drawing(renderer, *engine.getService<text::FontLibrary>().getDefaultFont(), {});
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
            busyWorld:on('hit', function(a, b, contact) benchmarkEvents = benchmarkEvents + 1 end)
            busyWorld:on('contactBegin', function(a, b, contact) benchmarkEvents = benchmarkEvents + 1 end)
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
        (void)BenchmarkLua::run(L, "for _, place in ipairs(benchmarkPlaces) do place:destroy() end quietWorld, busyWorld, benchmarkStep, benchmarkPlaces = nil, nil, nil, nil collectgarbage()");
    }
    // Hands 4000 3D bodies over to the mesh instances of a render world from Lua, as a frame of a game does, while they rest and while they move. Only the hand-over is timed, not the steps between.
    static void measureLuaHandOver3D(core::Engine& engine) {
        lua_State* L = engine.getService<lua::ScriptPlugin>().getState();
        // clang-format off
        const char* setup = R"(
            local physics3d = require('haylen.physics3d')
            local graphics3d = require('haylen.graphics3d')
            local collections = require('haylen.collections')
            local nodes = require('haylen.nodes')
            handOverPlace = nodes.newWorld()
            handOverWorld = physics3d.world(handOverPlace, {threads = 1, interpolate = true, maxBodies = 4100, gravity = {0, 0, 0}})
            handOverView = graphics3d.renderWorld(handOverPlace)
            local shape = physics3d.newBox({0.5, 0.5, 0.5})
            local mesh = graphics3d.newMesh({positions = shape:triangles()})
            local material = graphics3d.newMaterial()
            handOverBodies, handOverMeshes = handOverWorld:newBodyList(), handOverView:newInstanceList()
            for index = 0, 3999 do
                handOverBodies:add(handOverWorld:addBody({shape = shape, position = {index % 64, index // 64, 0}}))
                handOverMeshes:add(handOverView:add({mesh = mesh, materials = {material}}))
            end
            handOverPlaces = collections.newFloatBuffer(7 * 4000)
            function handOver()
                handOverWorld:readTransforms(handOverBodies, handOverPlaces, 1, true)
                handOverView:writeTransforms(handOverMeshes, handOverPlaces)
            end
            function handOverWake()
                for index = 1, #handOverBodies do
                    handOverBodies[index].linearVelocity = {0, 0, 1}
                end
            end
        )";
        // clang-format on
        if (!BenchmarkLua::run(L, setup)) {
            return;
        }

        for (const bool moving : {false, true}) {
            if (moving && !BenchmarkLua::run(L, "handOverWake()")) {
                return;
            }

            constexpr int kRuns = 240;
            std::vector<double> milliseconds;
            for (int run = 0; run < kRuns; ++run) {
                if (moving && !BenchmarkLua::run(L, "handOverWorld:step(1 / 60)")) {
                    return;
                }

                lua_getglobal(L, "handOver");
                const auto start = std::chrono::steady_clock::now();
                const int status = lua_pcall(L, 0, 0, 0);
                milliseconds.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
                if (status != LUA_OK) {
                    std::fprintf(stderr, "%s\n", lua_tostring(L, -1));
                    lua_pop(L, 1);
                    return;
                }
            }

            BenchmarkTable::addRow(moving ? "Hand-over of 4000 moving 3D bodies to meshes from Lua" : "Hand-over of 4000 3D bodies at rest to meshes from Lua", milliseconds);
        }

        (void)BenchmarkLua::run(L, "handOverPlace:destroy() handOverPlace, handOverWorld, handOverView, handOverBodies, handOverMeshes = nil, nil, nil, nil, nil collectgarbage()");
    }
};

int BenchmarkProgram::run(int argc, char** argv) {
    return BenchmarkGpu::run(argc, argv, &PhysicsBenchmark::run);
}

} // namespace haylen::bench
