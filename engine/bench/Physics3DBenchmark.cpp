#include <lua.hpp>

#include <chrono>
#include <cstdint>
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

#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Hearing3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/3d/physics/Senses3D.hpp"
#include "haylen/3d/physics/Sight3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "haylen/lua/ScriptPlugin.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/BenchmarkApp.hpp"
#include "support/BenchmarkLua.hpp"
#include "support/BenchmarkProgram.hpp"
#include "support/BenchmarkTable.hpp"

namespace haylen::bench {

// Times the 3D physics of the engine on the CPU: the step of piles of up to ten thousand boxes on one thread and on the job system, a chain, ragdolls and vehicles, the bulk sync of transforms, queries, senses, contact events and force fields, and the hand-over of the bodies to the meshes of a render world from Lua.
class Physics3DBenchmark final {
  public:
    static int run() {
        BenchmarkApp app(std::filesystem::temp_directory_path() / "haylen-physics3d-benchmark");
        std::map<std::string, std::vector<std::uint8_t>> files;
        files.emplace("haylen.json", bytes(R"({"name": "Physics 3D Benchmark", "identifier": "com.haylen.app.physics3dbenchmark"})"));
        files.emplace("source/main.lua", std::vector<std::uint8_t>{});
        const auto package = std::make_shared<io::MemoryPackage>("physics3d-benchmark", std::move(files));
        core::Engine& engine = app.play(package, [] { return std::make_unique<lua::Application>(); });

        std::printf("Workers of the job system: %zu\n", engine.getJobs().getWorkerCount());
        BenchmarkTable::printTitles("Scene");
        physics3d::Physics3DPlugin& physics3d = engine.getService<physics3d::Physics3DPlugin>();
        const std::shared_ptr<nodes::World> nodesWorld = engine.getService<nodes::NodesPlugin>().createWorld();
        for (const int count : {4000, 10000}) {
            for (const int threads : {1, 4}) {
                measurePile3D(physics3d, *nodesWorld, count, threads);
            }
        }

        measureRoomyPile3D(physics3d, *nodesWorld);
        measureChain3D(physics3d, *nodesWorld);
        measureRagdolls3D(physics3d, *nodesWorld);
        measureVehicles3D(physics3d, *nodesWorld);
        measureSync3D(physics3d, *nodesWorld);
        measureQueries3D(physics3d, *nodesWorld);
        measureSenses3D(physics3d, *nodesWorld);
        measureEvents3D(physics3d, *nodesWorld);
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

    // Runs `warmup` steps of a 3D world, then times `steps` steps and reports the average.
    static void measureSteps3D(const std::string& name, physics3d::PhysicsWorld3D& world, int warmup, int steps) {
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
    static std::vector<physics3d::Body3D> addPile3D(physics3d::Physics3DPlugin& physics3d, physics3d::PhysicsWorld3D& world, int count) {
        const std::shared_ptr<const physics3d::CollisionShape3D> floor = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {30.0F, 1.0F, 30.0F}}});
        const std::shared_ptr<const physics3d::CollisionShape3D> wall = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {1.0F, 20.0F, 30.0F}}});
        const std::shared_ptr<const physics3d::CollisionShape3D> crate = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.5F, 0.5F, 0.5F}}});
        world.addBody({.type = physics3d::Body3D::Type::Static, .shape = floor, .position = {0.0F, -0.5F, 0.0F}});
        world.addBody({.type = physics3d::Body3D::Type::Static, .shape = wall, .position = {-15.0F, 10.0F, 0.0F}});
        world.addBody({.type = physics3d::Body3D::Type::Static, .shape = wall, .position = {15.0F, 10.0F, 0.0F}});
        std::vector<physics3d::Body3D> bodies;
        bodies.reserve(static_cast<std::size_t>(count));
        for (int index = 0; index < count; ++index) {
            const math::Vec3 position{static_cast<float>(index % 20) * 0.9F - 9.0F, 1.0F + static_cast<float>(index / 400) * 0.9F, static_cast<float>((index / 20) % 20) * 0.9F - 9.0F};
            bodies.push_back(world.addBody({.shape = crate, .position = position}));
        }

        return bodies;
    }

    static void measurePile3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld, int count, int threads) {
        physics3d::WorldSettings3D settings = physics3d.getDefaultSettings();
        settings.threads = threads;
        if (count > 4000) {
            settings.maxBodyPairs = 131072;
            settings.maxContactConstraints = 65536;
        }

        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, settings);
        static_cast<void>(addPile3D(physics3d, *world, count));
        measureSteps3D(std::format("3D pile of {} boxes falling, {}", count, threadCount(threads)), *world, 0, 240);
    }

    // The same pile in a world with room for 65536 contacts, as a bin of thousands of toys asks for, whose steps lay out a contact of the largest kind for each of them.
    static void measureRoomyPile3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        physics3d::WorldSettings3D settings = physics3d.getDefaultSettings();
        settings.threads = 1;
        settings.maxBodyPairs = 131072;
        settings.maxContactConstraints = 65536;
        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, settings);
        static_cast<void>(addPile3D(physics3d, *world, 4000));
        measureSteps3D("3D pile of 4000 boxes falling, 1 thread, room for 65536 contacts", *world, 0, 240);
    }

    // A chain of 100 links on point joints that hangs from the world and swings.
    static void measureChain3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
        const std::shared_ptr<const physics3d::CollisionShape3D> link = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Capsule{.height = 0.6F, .radius = 0.1F}});
        std::optional<physics3d::Body3D> previous;
        for (int index = 0; index < 100; ++index) {
            const float x = static_cast<float>(index) * 0.5F;
            const physics3d::Body3D body = world->addBody({.shape = link, .position = {x, 20.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi * 0.5F)});
            world->addJoint(physics3d::Joint3D::Type::Point, body, previous, {.point = {x - 0.25F, 20.0F, 0.0F}});
            previous = body;
        }

        measureSteps3D("3D chain of 100 links on point joints", *world, 0, 240);
    }

    static void measureSync3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        for (const bool blended : {false, true}) {
            physics3d::WorldSettings3D settings = physics3d.getDefaultSettings();
            settings.interpolate = blended;
            const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, settings);
            const std::vector<physics3d::Body3D> bodies = addPile3D(physics3d, *world, 5000);
            world->step(kStep);
            std::vector<float> values(bodies.size() * physics3d::PhysicsWorld3D::kTransformFloats);
            const std::optional<float> blend = blended ? std::optional(0.5F) : std::nullopt;
            BenchmarkTable::measureCold(std::string("Read the transforms of 5000 3D bodies") + (blended ? ", interpolated" : ""), 200, [&world, &bodies, &values, blend] { world->readTransforms(bodies, values, blend); });
        }
    }

    // A thousand guards stand in a grid among a hundred players and look with sights of 12 meters, and listen to a noise of each player, which the world steps with and without the senses.
    static void measureSenses3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        for (const bool sensing : {false, true}) {
            const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
            const std::shared_ptr<const physics3d::CollisionShape3D> guardShape = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.6F, 1.8F, 0.6F}}});
            physics3d::Senses3D senses(*world);
            std::vector<std::unique_ptr<physics3d::Sight3D>> sights;
            std::vector<std::unique_ptr<physics3d::Hearing3D>> hearings;
            for (int index = 0; index < 1000; ++index) {
                const math::Vec3 position{static_cast<float>(index % 40) * 3.0F, 0.9F, static_cast<float>(index / 40) * 3.0F};
                const physics3d::Body3D guard = world->addBody({.type = physics3d::Body3D::Type::Kinematic, .shape = guardShape, .position = position, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.7F)});
                if (sensing) {
                    sights.push_back(std::make_unique<physics3d::Sight3D>(senses, physics3d::Sight3D::Options{.body = guard, .range = 12.0F, .mask = 2}));
                    hearings.push_back(std::make_unique<physics3d::Hearing3D>(senses, physics3d::Hearing3D::Options{.body = guard, .range = 20.0F}));
                }
            }

            std::vector<physics3d::Body3D> players;
            for (int index = 0; index < 100; ++index) {
                const math::Vec3 position{static_cast<float>(index % 10) * 12.0F + 1.5F, 0.9F, static_cast<float>(index / 10) * 7.5F + 1.5F};
                players.push_back(world->addBody({.type = physics3d::Body3D::Type::Kinematic, .shape = guardShape, .position = position, .filter = {.category = 2}}));
            }

            if (sensing) {
                // clang-format off
                world->addStepHook(physics3d::PhysicsWorld3D::StepPhase::Before, [&players, &senses](float) {
                    for (const physics3d::Body3D& player : players) {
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
        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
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
        std::vector<physics3d::Body3D> bodies;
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
        physics3d::WorldSettings3D settings = physics3d.getDefaultSettings();
        settings.sleepEnabled = false;
        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, settings);
        for (const physics3d::Body3D& body : addPile3D(physics3d, *world, 2000)) {
            physics3d::Body3D crate = body;
            crate.setEvents({.persist = true, .hit = true});
        }

        measureSteps3D("3D pile of 2000 crates reporting every contact", *world, 120, 120);
        const physics3d::ForceField3D wind(*world, {.kind = physics3d::ForceField3D::Kind::Wind, .size = {30.0F, 40.0F, 30.0F}, .strength = 2.0F, .direction = {1.0F, 0.0F, 0.0F}});
        measureSteps3D("3D pile of 2000 crates in a wind field", *world, 0, 120);
    }

    // A ground of 200 meters whose top lies at zero.
    static void addGround3D(physics3d::Physics3DPlugin& physics3d, physics3d::PhysicsWorld3D& world) {
        const std::shared_ptr<const physics3d::CollisionShape3D> ground = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {200.0F, 1.0F, 200.0F}}});
        world.addBody({.type = physics3d::Body3D::Type::Static, .shape = ground, .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
    }

    // A hundred figures of eleven parts, a trunk with a head, two arms and two legs of two parts each, that fall limp in heaps of ten.
    static void measureRagdolls3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        const math::Quat down = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kPi);
        std::vector<animation3d::Skeleton3D::Bone> bones;
        bones.push_back({.name = "hips", .parent = std::nullopt, .rest = {.position = {0.0F, 1.0F, 0.0F}}});
        bones.push_back({.name = "chest", .parent = 0, .rest = {.position = {0.0F, 0.3F, 0.0F}}});
        bones.push_back({.name = "head", .parent = 1, .rest = {.position = {0.0F, 0.35F, 0.0F}}});
        bones.push_back({.name = "leftArm", .parent = 1, .rest = {.position = {-0.28F, 0.25F, 0.0F}, .rotation = down}});
        bones.push_back({.name = "leftHand", .parent = 3, .rest = {.position = {0.0F, 0.32F, 0.0F}}});
        bones.push_back({.name = "rightArm", .parent = 1, .rest = {.position = {0.28F, 0.25F, 0.0F}, .rotation = down}});
        bones.push_back({.name = "rightHand", .parent = 5, .rest = {.position = {0.0F, 0.32F, 0.0F}}});
        bones.push_back({.name = "leftLeg", .parent = 0, .rest = {.position = {-0.12F, -0.05F, 0.0F}, .rotation = down}});
        bones.push_back({.name = "leftFoot", .parent = 7, .rest = {.position = {0.0F, 0.45F, 0.0F}}});
        bones.push_back({.name = "rightLeg", .parent = 0, .rest = {.position = {0.12F, -0.05F, 0.0F}, .rotation = down}});
        bones.push_back({.name = "rightFoot", .parent = 9, .rest = {.position = {0.0F, 0.45F, 0.0F}}});

        const auto skeleton = std::make_shared<const animation3d::Skeleton3D>(bones);
        const std::shared_ptr<const physics3d::CollisionShape3D> trunk = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.34F, 0.26F, 0.2F}}});
        const std::shared_ptr<const physics3d::CollisionShape3D> head = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Sphere{.radius = 0.12F}});
        const std::shared_ptr<const physics3d::CollisionShape3D> limb = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Capsule{.height = 0.32F, .radius = 0.06F}});
        std::vector<physics3d::Ragdoll3D::Part> parts;
        for (const animation3d::Skeleton3D::Bone& bone : bones) {
            const bool body = bone.name == "hips" || bone.name == "chest";
            parts.push_back({.bone = bone.name, .shape = body ? trunk : bone.name == "head" ? head : limb, .position = {0.0F, body ? 0.13F : 0.18F, 0.0F}, .swingLimit = body ? 0.4F : 1.0F});
        }

        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
        addGround3D(physics3d, *world);
        std::vector<std::unique_ptr<physics3d::Ragdoll3D>> dolls;
        for (int index = 0; index < 100; ++index) {
            const math::Vec3 place{static_cast<float>(index % 10) * 4.0F - 18.0F, 1.0F + static_cast<float>(index / 10) * 2.2F, 0.0F};
            dolls.push_back(std::make_unique<physics3d::Ragdoll3D>(*world, physics3d::Ragdoll3D::Options{.skeleton = skeleton, .parts = parts, .placement = {.position = place, .rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(index) * 0.7F)}}));
        }

        measureSteps3D("100 3D ragdolls of 11 parts falling into heaps", *world, 0, 240);
    }

    // A hundred cars of four wheels that drive in circles at full throttle, each on a place of its own.
    static void measureVehicles3D(physics3d::Physics3DPlugin& physics3d, nodes::World& nodesWorld) {
        const std::shared_ptr<physics3d::PhysicsWorld3D> world = physics3d.createWorld(nodesWorld, physics3d.getDefaultSettings());
        addGround3D(physics3d, *world);
        physics3d::WheeledVehicle3D::Options options{.shape = physics3d.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}}), .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            options.wheels.push_back({.position = position, .maxSteerAngle = position.z < 0.0F ? 0.5F : 0.0F});
        }

        options.differentials.push_back({.leftWheel = 0, .rightWheel = 1});
        std::vector<std::unique_ptr<physics3d::WheeledVehicle3D>> cars;
        for (int index = 0; index < 100; ++index) {
            options.position = {static_cast<float>(index % 10) * 18.0F - 81.0F, 1.0F, static_cast<float>(index / 10) * 18.0F - 81.0F};
            cars.push_back(std::make_unique<physics3d::WheeledVehicle3D>(*world, options));
            cars.back()->setInput({.forward = 1.0F, .right = 1.0F});
        }

        measureSteps3D("100 3D cars of 4 wheels driving in circles", *world, 60, 240);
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
                handOverWorld:readTransforms(handOverBodies, handOverPlaces, 1, {interpolated = true})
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

        static_cast<void>(BenchmarkLua::run(L, "handOverPlace:destroy() handOverPlace, handOverWorld, handOverView, handOverBodies, handOverMeshes = nil, nil, nil, nil, nil collectgarbage()"));
    }
};

int BenchmarkProgram::run(int, char**) {
    return Physics3DBenchmark::run();
}

} // namespace haylen::bench
