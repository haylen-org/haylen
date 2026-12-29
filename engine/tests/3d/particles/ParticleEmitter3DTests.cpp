#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/3d/particles/HeightField3D.hpp"
#include "haylen/3d/particles/MeshShape3D.hpp"
#include "haylen/3d/particles/Module3DProvider.hpp"
#include "haylen/3d/particles/Modules3DClient.hpp"
#include "haylen/3d/particles/ParticleEmitter3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/3d/particles/Trail3D.hpp"
#include "haylen/3d/particles/VectorField3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/procedural/DistanceField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::particles3d {

// The emitters of 3D particles: where they spawn, how what moves them moves them, what their observers do and what a frame of them costs.
class Emitter3DTest : public ::testing::Test {
  protected:
    using Shape = EmitterConfig3D::Shape;
    using Observer = EmitterConfig3D::Observer;

    static constexpr float kStep = 1.0F / 32.0F;
    static constexpr float kNear = 1e-3F;

    // An emitter with what each of its particles holds after every step.
    struct Case {
        std::string name;
        EmitterConfig3D config;
        std::function<bool(const ParticleEmitter3D::Particle&)> holds;
    };

    // A module of a plugin that pushes every particle along `x`.
    class Wind final : public Module3DProvider {
      public:
        void update(const Module3DClient::Step& step) override {
            const varn::dataview::DataView velocities = varn::dataview::DataView::share(step.velocities);
            for (math::Vec3& velocity : std::span<math::Vec3>(reinterpret_cast<math::Vec3*>(velocities.data()), step.count)) {
                velocity.x = 50.0F;
            }
        }
    };

    // The surface, the inside and the edges of a box of 2 meters.
    [[nodiscard]] static std::shared_ptr<MeshShape3D> makeBox() {
        graphics3d::MeshData3D box;
        for (int corner = 0; corner < 8; ++corner) {
            box.positions.push_back({(corner & 1) != 0 ? 1.0F : -1.0F, (corner & 2) != 0 ? 1.0F : -1.0F, (corner & 4) != 0 ? 1.0F : -1.0F});
        }

        box.indices = {0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5};
        return std::make_shared<MeshShape3D>(box, MeshShape3D::Options{});
    }

    // How many coordinates of the place lie on a side of the box, and whether none lies past one.
    [[nodiscard]] static int countSides(math::Vec3 place) {
        int sides = 0;
        for (const float value : {place.x, place.y, place.z}) {
            if (std::fabs(value) > 1.0F + kNear) {
                return -1;
            }

            sides += std::fabs(std::fabs(value) - 1.0F) < kNear ? 1 : 0;
        }

        return sides;
    }

    [[nodiscard]] static std::vector<Case> makeCases() {
        const std::shared_ptr<MeshShape3D> box = makeBox();
        const math::FloatRange still{0.0F, 0.0F};
        const auto anywhere = [](const ParticleEmitter3D::Particle&) { return true; };
        // clang-format off
        return {
            {"sphere", {.speed = still, .shape = Shape::Sphere, .shapeSize = {2.0F, 0.0F, 0.0F}, .shapeSurface = true}, [](const ParticleEmitter3D::Particle& particle) {
                return std::fabs(particle.position.getLength() - 2.0F) < kNear;
            }},
            {"hemisphere", {.speed = still, .shape = Shape::Hemisphere, .shapeSize = {2.0F, 0.0F, 0.0F}}, [](const ParticleEmitter3D::Particle& particle) {
                return particle.position.y >= 0.0F && particle.position.getLength() <= 2.0F + kNear;
            }},
            {"box", {.speed = still, .shape = Shape::Box, .shapeSize = {1.0F, 1.0F, 1.0F}, .shapeSurface = true}, [](const ParticleEmitter3D::Particle& particle) {
                return countSides(particle.position) >= 1;
            }},
            {"cone", {.speed = still, .spread = 1.0F, .shape = Shape::Cone, .shapeSize = {1.0F, 2.0F, 0.0F}}, [](const ParticleEmitter3D::Particle& particle) {
                const float height = particle.position.y;
                return height >= 0.0F && height <= 2.0F && std::hypot(particle.position.x, particle.position.z) <= 1.0F + height * std::tan(0.5F) + kNear;
            }},
            {"ring", {.speed = still, .shape = Shape::Ring, .shapeSize = {2.0F, 0.0F, 0.0F}, .shapeThickness = 0.5F}, [](const ParticleEmitter3D::Particle& particle) {
                return std::hypot(std::hypot(particle.position.x, particle.position.z) - 2.0F, particle.position.y) <= 0.25F + kNear;
            }},
            {"mesh", {.speed = still, .shape = Shape::Mesh, .shapeMesh = box}, [](const ParticleEmitter3D::Particle& particle) {
                return countSides(particle.position) >= 1;
            }},
            {"meshVolume", {.speed = still, .shape = Shape::MeshVolume, .shapeMesh = box}, [](const ParticleEmitter3D::Particle& particle) {
                return countSides(particle.position) >= 0;
            }},
            {"meshEdge", {.speed = still, .shape = Shape::MeshEdge, .shapeMesh = box}, [](const ParticleEmitter3D::Particle& particle) {
                return countSides(particle.position) >= 2;
            }},
            {"outward", {.speed = {1.0F, 2.0F}, .directionMode = EmitterConfig3D::DirectionMode::Outward, .spread = 0.0F, .shape = Shape::Sphere, .shapeSize = {1.0F, 0.0F, 0.0F}}, [](const ParticleEmitter3D::Particle& particle) {
                return math::Vec3::dot(particle.position.getNormalized(), particle.velocity.getNormalized()) > 0.999F;
            }},
            {"floor", {.speed = {2.0F, 4.0F}, .gravity = {0.0F, -9.81F, 0.0F}, .collision = {.type = EmitterConfig3D::Collision::Type::Floor, .y = -1.0F}, .startSize = still, .endSize = still}, [](const ParticleEmitter3D::Particle& particle) {
                return particle.position.y >= -1.0F - kNear;
            }},
            {"heights", {.speed = {2.0F, 4.0F}, .spread = 1.0F, .gravity = {0.0F, -9.81F, 0.0F}, .collision = {.type = EmitterConfig3D::Collision::Type::Heights}, .startSize = still, .endSize = still}, [](const ParticleEmitter3D::Particle& particle) {
                return particle.position.y >= particle.position.x * 0.1F - 0.5F - kNear;
            }},
            {"field", {.speed = {2.0F, 4.0F}, .spread = 1.0F, .gravity = {0.0F, -9.81F, 0.0F}, .collision = {.type = EmitterConfig3D::Collision::Type::Field}, .startSize = still, .endSize = still}, [](const ParticleEmitter3D::Particle& particle) {
                return (particle.position - math::Vec3{0.0F, -1.5F, 0.0F}).getLength() >= 0.95F;
            }},
            {"walls", {.speed = {4.0F, 8.0F}, .spread = 6.2832F, .collision = {.type = EmitterConfig3D::Collision::Type::Bounds, .area = {{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}}, .startSize = still, .endSize = still}, [](const ParticleEmitter3D::Particle& particle) {
                return countSides(particle.position) >= 0;
            }},
            {"wrap", {.speed = {4.0F, 8.0F}, .spread = 6.0F, .bounds = math::Box3D{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, .boundsMode = EmitterConfig3D::BoundsMode::Wrap}, [](const ParticleEmitter3D::Particle& particle) {
                return countSides(particle.position) >= 0;
            }},
            {"forces", {.prewarm = 0.5F, .speed = {0.0F, 1.0F}, .speedCurve = math::EasingCurve(math::Easing::Type::QuadOut), .radialAcceleration = {-2.0F, 2.0F}, .tangentialAcceleration = {1.0F, 3.0F}, .damping = 0.5F, .turbulence = {.strength = 4.0F}, .attractors = {{.position = {0.0F, 1.0F, 0.0F}, .strength = 5.0F}}, .spin = {-2.0F, 2.0F}, .trail = {.length = 4}}, anywhere},
            {"overflow", {.speed = {1e38F, 3e38F}, .radialAcceleration = {3e38F, 3e38F}, .shape = Shape::Ring, .shapeSize = {3e38F, 0.0F, 0.0F}, .shapeThickness = 3e38F}, anywhere},
        };
        // clang-format on
    }

    test::EngineFixture fixture;
};

// The same seed plays the same particles to the bit, on one thread or on every worker, and no particle ever stands where its shape, its walls or its ground does not allow, or nowhere at all.
TEST_F(Emitter3DTest, PlaysTheSameParticlesForASeedAndKeepsThemWhereTheyBelong) {
    std::vector<float> slope;
    for (int sample = 0; sample < 9; ++sample) {
        slope.push_back(static_cast<float>(sample % 3) * 10.0F * 0.1F - 1.5F);
    }

    const auto ground = std::make_shared<HeightField3D>(physics3d::CollisionShape3D::HeightField{.heights = slope, .sampleCount = 3, .scale = {10.0F, 1.0F, 10.0F}, .offset = {-10.0F, 0.0F, -10.0F}});
    const auto ball = std::make_shared<procedural3d::DistanceField3D>(procedural3d::DistanceField3D::Options{.width = 25, .height = 25, .depth = 25, .spacing = 0.125F, .origin = {-1.5F, -1.5F, -1.5F}});
    ball->apply({.shape = {.radius = 1.0F}});
    for (Case& played : makeCases()) {
        SCOPED_TRACE(played.name);
        played.config.maxParticles = 6000;
        played.config.rate = 4000.0F;
        played.config.bursts = {{.count = {4500, 5000}}};
        ParticleEmitter3D emitter(played.config, 7);
        ParticleEmitter3D twin(played.config, 7);
        emitter.setCollisionHeights(ground);
        twin.setCollisionHeights(ground);
        emitter.setCollisionField({.field = ball, .position = {0.0F, -1.5F, 0.0F}});
        twin.setCollisionField({.field = ball, .position = {0.0F, -1.5F, 0.0F}});
        for (int step = 0; step < 24; ++step) {
            emitter.update(kStep);
            twin.update(kStep, fixture.engine().getJobs());
            ASSERT_TRUE(std::ranges::equal(emitter.getPositions(), twin.getPositions()));
            for (std::size_t index = 0; index < emitter.getCount(); ++index) {
                const ParticleEmitter3D::Particle particle = emitter.getParticle(index);
                ASSERT_TRUE(particle.position.isFinite() && particle.velocity.isFinite());
                ASSERT_TRUE(played.holds(particle)) << particle.position.x << ", " << particle.position.y << ", " << particle.position.z;
            }
        }

        EXPECT_TRUE(played.name == "overflow" || emitter.getCount() > 0);
    }
}

// A vector field speeds the particles up, or carries them at the speed of its wind with a grip, in the world or along the axes of its emitter, and leaves the ones outside of its area alone.
TEST_F(Emitter3DTest, FollowsTheVectorsOfAField) {
    using Space = PlacedVectorField3D::Space;
    const auto wind = std::make_shared<VectorField3D>(VectorField3D::Options{.width = 2, .height = 2, .depth = 2, .area = {{-8.0F, -8.0F, -8.0F}, {8.0F, 8.0F, 8.0F}}}, [](math::Vec3) { return math::Vec3{1.0F, 0.0F, 0.0F}; });
    const std::vector<std::tuple<std::string_view, PlacedVectorField3D, float, math::Vec3>> cases{
        {"push", {.field = wind, .strength = 3.0F}, 1.0F, {3.0F, 0.0F, 0.0F}}, {"wind", {.field = wind, .strength = 2.0F, .grip = 60.0F}, 1.0F, {2.0F, 0.0F, 0.0F}}, {"scaled", {.field = wind, .strength = 2.0F, .grip = 60.0F}, 2.0F, {2.0F, 0.0F, 0.0F}}, {"turned", {.field = wind, .strength = 2.0F, .grip = 60.0F, .space = Space::Emitter}, 1.0F, {0.0F, 2.0F, 0.0F}}, {"elsewhere", {.field = wind, .position = {0.0F, 20.0F, 0.0F}}, 1.0F, {}},
    };
    for (const auto& [name, placed, scale, velocity] : cases) {
        ParticleEmitter3D emitter({.rate = 0.0F, .lifetime = {9.0F, 9.0F}, .speed = {0.0F, 0.0F}});
        emitter.setRotation(math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, math::Math::kHalfPi));
        emitter.setScale(scale);
        emitter.setVectorField(placed);
        emitter.burst(1);
        for (int step = 0; step < 32; ++step) {
            emitter.update(1.0F / 32.0F);
        }

        ASSERT_EQ(emitter.getCount(), 1U) << name;
        const math::Vec3 seen = emitter.getParticle(0).velocity;
        EXPECT_LT((seen - velocity).getLength(), 0.01F) << name << " moves at " << seen.x << ", " << seen.y << ", " << seen.z;
    }
}

// A particle that leaves the bounds on one side comes back past the wall between the two sides.
TEST_F(Emitter3DTest, BringsAParticleBackPastAWallBetweenTheSidesOfItsBounds) {
    const std::shared_ptr<nodes::World> scene = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
    physics3d::Physics3DPlugin& physics = fixture.engine().getService<physics3d::Physics3DPlugin>();
    const std::shared_ptr<physics3d::PhysicsWorld3D> bodies = physics.getWorld(*scene);
    static_cast<void>(bodies->addBody({.type = physics3d::Body3D::Type::Static, .shape = physics.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.1F, 4.0F, 4.0F}}}), .position = {-0.25F, 0.0F, 0.0F}}));
    ParticleEmitter3D emitter({.rate = 0.0F, .lifetime = {9.0F, 9.0F}, .speed = {4.0F, 4.0F}, .direction = {1.0F, 0.0F, 0.0F}, .spread = 0.0F, .collision = {.type = EmitterConfig3D::Collision::Type::World}, .bounds = math::Box3D{{-1.0F, -1.0F, -1.0F}, {1.0F, 1.0F, 1.0F}}, .boundsMode = EmitterConfig3D::BoundsMode::Wrap, .startSize = {0.0F, 0.0F}, .endSize = {0.0F, 0.0F}});
    emitter.setCollisionWorld(bodies);
    emitter.burst(1);
    for (int step = 0; step < 12; ++step) {
        emitter.update(kStep);
    }

    EXPECT_NEAR(emitter.getParticle(0).position.x, -0.5F, kNear);
}

TEST_F(Emitter3DTest, SlowParticlesStickAndDieAndOnlyABounceComesToRest) {
    using Collision = EmitterConfig3D::Collision;
    // clang-format off
    const auto land = [](Collision::Result result) {
        ParticleEmitter3D snow({.rate = 0.0F, .lifetime = {60.0F, 60.0F}, .speed = {0.4F, 0.4F}, .direction = {1.0F, -1.0F, 0.0F}, .spread = 0.0F, .collision = {.type = Collision::Type::Floor, .y = -0.1F, .result = result}, .startSize = {0.0F, 0.0F}, .endSize = {0.0F, 0.0F}});
        snow.burst(1);
        for (int step = 0; step < 32; ++step) {
            snow.update(kStep);
        }

        return snow.getCount() == 0 ? math::Vec3{-1.0F, -1.0F, -1.0F} : snow.getParticle(0).velocity;
    };
    // clang-format on
    const math::Vec3 rested = land(Collision::Result::Bounce);
    EXPECT_NEAR(rested.x, 0.2828F, kNear);
    EXPECT_NEAR(rested.y, 0.0F, kNear);
    EXPECT_EQ(land(Collision::Result::Stick), math::Vec3{});
    EXPECT_EQ(land(Collision::Result::Die), (math::Vec3{-1.0F, -1.0F, -1.0F}));
}

TEST_F(Emitter3DTest, ObserversActOnceTheirConditionComesTrue) {
    const EmitterConfig3D config{
        .rate = 0.0F,
        .bursts = {{.count = {1, 1}}},
        .lifetime = {5.0F, 5.0F},
        .speed = {0.0F, 0.0F},
        .gravity = {0.0F, -10.0F, 0.0F},
        .collision = {.type = EmitterConfig3D::Collision::Type::Floor, .y = -1.0F, .result = EmitterConfig3D::Collision::Result::Stick},
        .observers =
            {
                {.name = "landed", .condition = Observer::Condition::Collision, .action = Observer::Action::Event},
                {.condition = Observer::Condition::Collision, .action = Observer::Action::Change, .change = {.rate = 32.0F}},
                {.name = "crowd", .condition = Observer::Condition::Count, .above = 3.0F, .action = Observer::Action::Event},
            },
    };
    ParticleEmitter3D emitter(config);
    std::vector<ParticleEmitter3D::Observation> seen;
    int updates = 0;
    // clang-format off
    const core::Connection connection = emitter.observed.connect([&](std::span<const ParticleEmitter3D::Observation> batch) {
        seen.insert(seen.end(), batch.begin(), batch.end());
        ++updates;
    });
    // clang-format on
    for (int step = 0; step < 12; ++step) {
        emitter.update(kStep);
    }

    ASSERT_TRUE(seen.empty());
    EXPECT_EQ(emitter.getCount(), 1U);
    for (int step = 0; step < 12; ++step) {
        emitter.update(kStep);
    }

    ASSERT_EQ(seen.size(), 2U);
    EXPECT_EQ(updates, 2);
    EXPECT_EQ(seen[0].name, "landed");
    EXPECT_NEAR(seen[0].position.y, -0.95F, kNear);
    EXPECT_EQ(seen[1].name, "crowd");

    // A restart takes back the rate that the observer changed.
    emitter.restart();
    emitter.update(kStep);
    EXPECT_EQ(emitter.getCount(), 1U);
    emitter.update(kStep);
    EXPECT_EQ(emitter.getCount(), 1U);

    // A new configuration takes the change back as well, and the condition that still holds brings it again.
    const EmitterConfig3D crowded{.rate = 32.0F, .lifetime = {5.0F, 5.0F}, .observers = {{.condition = Observer::Condition::Count, .above = 3.0F, .action = Observer::Action::Change, .change = {.rate = 0.0F}}}};
    ParticleEmitter3D full(crowded);
    for (int step = 0; step < 12; ++step) {
        full.update(kStep);
    }

    ASSERT_EQ(full.getCount(), 4U);
    full.setConfig(crowded);
    for (int step = 0; step < 12; ++step) {
        full.update(kStep);
    }

    EXPECT_EQ(full.getCount(), 5U);

    EmitterConfig3D wrong = config;
    wrong.observers[0].below = 1.0F;
    EXPECT_THROW(emitter.setConfig(wrong), std::invalid_argument);
    wrong = config;
    wrong.observers[2].above.reset();
    EXPECT_THROW(emitter.setConfig(wrong), std::invalid_argument);
    EXPECT_EQ(emitter.getCount(), 1U);
}

TEST_F(Emitter3DTest, FiresTheBurstsOfANewConfigurationFromTheMomentOfTheCycleOn) {
    ParticleEmitter3D renewed({.rate = 0.0F, .bursts = {{.time = 0.1F, .count = {1, 1}, .cycles = 3, .interval = 0.1F}}, .cycle = EmitterConfig3D::Cycle::Loop, .duration = 1.0F, .lifetime = {10.0F, 10.0F}});
    renewed.update(0.5F);
    ASSERT_EQ(renewed.getCount(), 3U);
    EmitterConfig3D changed = renewed.getConfig();
    changed.bursts = {{.time = 0.2F, .count = {10, 10}}, {.time = 0.7F, .count = {20, 20}}};
    renewed.setConfig(changed);
    renewed.update(0.1F);
    EXPECT_EQ(renewed.getCount(), 3U);
    renewed.update(0.2F);
    EXPECT_EQ(renewed.getCount(), 23U);
    changed.bursts = {{.time = 0.2F, .count = {10, 10}}, {.time = 0.5F, .count = {5, 5}}, {.time = 0.7F, .count = {20, 20}}};
    renewed.setConfig(changed);
    renewed.update(0.1F);
    EXPECT_EQ(renewed.getCount(), 23U);
    renewed.update(0.4F);
    EXPECT_EQ(renewed.getCount(), 33U);
}

TEST_F(Emitter3DTest, RunsTheModulesOfPluginsThatItNames) {
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const Particles3DPlugin& plugin = fixture.engine().getService<Particles3DPlugin>();
    Wind wind;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    fixture.engine().getClient<Modules3DClient>().add("test.wind", wind.getClient(), owner);
    ParticleEmitter3D emitter({.rate = 0.0F, .bursts = {{.count = {4, 4}}}, .speed = {0.0F, 0.0F}, .modules = {plugin.findModule("test.wind")}});
    emitter.update(0.1F);
    emitter.update(0.1F);
    ASSERT_EQ(emitter.getCount(), 4U);
    EXPECT_FLOAT_EQ(emitter.getParticle(3).velocity.x, 50.0F);

    lifetimes.end(owner);
    EXPECT_THROW(emitter.update(0.1F), std::logic_error);
}

// The particles, their trails, the attractors of the world and the ribbon of a trail keep their places in the world as its origin moves, and the origin that moves is no motion of the emitter.
TEST_F(Emitter3DTest, KeepsItsParticlesInPlaceAsTheOriginMoves) {
    Particles3DPlugin& plugin = fixture.engine().getService<Particles3DPlugin>();
    const math::DVec3 offset{192.0, 0.0, -64.0};
    const math::Vec3 place{200.0F, 0.0F, -60.0F};
    const EmitterConfig3D config{.rate = 100.0F, .lifetime = {4.0F, 4.0F}, .attractors = {{.position = {202.0F, 3.0F, -60.0F}, .strength = 20.0F, .radius = 50.0F, .space = EmitterConfig3D::Attractor::Space::World}}, .trail = {.length = 4}};
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const std::shared_ptr<ParticleEmitter3D> moved = plugin.makeEmitter(config, 7);
    const std::shared_ptr<ParticleEmitter3D> still = plugin.makeEmitter(config, 7);
    const std::shared_ptr<Trail3D> trail = plugin.makeTrail({.lifetime = 60.0F});
    moved->setPosition(place);
    still->setPosition(place);
    trail->setPosition(place);
    world->addPart(moved);
    world->addPart(trail);
    // clang-format off
    const auto play = [&](math::Vec3 end) {
        for (int step = 0; step < 16; ++step) {
            moved->update(kStep);
            still->update(kStep);
        }

        trail->update(kStep);
        trail->setPosition(end);
        trail->update(kStep);
        world->prepareParts();
    };
    // clang-format on
    play(place + math::Vec3{1.0F, 0.0F, 0.0F});
    world->setOrigin(offset);
    EXPECT_NEAR(trail->getPoint(0).x, 9.0F, kNear);
    play(offset.rebase(place + math::Vec3{2.0F, 0.0F, 0.0F}));

    ASSERT_GT(moved->getCount(), 0U);
    ASSERT_EQ(moved->getCount(), still->getCount());
    for (std::size_t index = 0; index < moved->getCount(); ++index) {
        ASSERT_LT(math::Vec3::distance(moved->getParticle(index).position, offset.rebase(still->getParticle(index).position)), 0.01F) << index;
    }

    const graphics3d::RenderWorld3D::Instances shown = world->getInstances();
    ASSERT_EQ(shown.bounds.size(), 3U);
    for (const math::Sphere3D& bounds : shown.bounds) {
        EXPECT_LT(math::Vec3::distance(bounds.center, offset.rebase(place)), 30.0F);
    }
}

// The noise that pushes the particles and the flame of the light move as far in ten seconds after a month as on the first day, and no frame jumps.
TEST_F(Emitter3DTest, KeepsThePaceOfItsNoiseAfterAMonth) {
    constexpr float kFrame = 1.0F / 60.0F;
    constexpr float kMonth = 2600000.0F;
    struct Pace {
        float turbulence = 0.0F;
        float flame = 0.0F;
        float largestPush = 0.0F;
        float largestFlame = 0.0F;
    };

    // clang-format off
    const auto measure = [this](float age) {
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::shared_ptr<ParticleEmitter3D> emitter = fixture.engine().getService<Particles3DPlugin>().makeEmitter({.rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {0.0F, 0.0F}, .turbulence = {.strength = 1000.0F, .speed = 2.0F}, .light = EmitterConfig3D::Light{.flicker = {.speed = 8.0F, .amount = 0.5F}}});
        world->addPart(emitter);
        emitter->update(age);
        Pace pace;
        std::optional<math::Vec3> push;
        std::optional<float> flame;
        for (int frame = 0; frame < 600; ++frame) {
            emitter->clear();
            emitter->burst(1);
            emitter->update(kFrame);
            world->prepareParts();
            const math::Vec3 pushed = emitter->getParticle(0).velocity;
            const float lit = world->getLights().front().intensity;
            const float moved = math::Vec3::distance(pushed, push.value_or(pushed));
            const float wavered = std::fabs(lit - flame.value_or(lit));
            push = pushed;
            flame = lit;
            pace.turbulence += moved;
            pace.flame += wavered;
            pace.largestPush = std::max(pace.largestPush, moved);
            pace.largestFlame = std::max(pace.largestFlame, wavered);
        }

        return pace;
    };
    // clang-format on
    const Pace first = measure(0.0F);
    const Pace later = measure(kMonth);
    ASSERT_GT(first.turbulence, 0.0F);
    ASSERT_GT(first.flame, 0.0F);
    EXPECT_NEAR(later.turbulence / first.turbulence, 1.0F, 0.3F);
    EXPECT_NEAR(later.flame / first.flame, 1.0F, 0.3F);
    EXPECT_LT(later.largestPush, first.largestPush * 1.5F);
    EXPECT_LT(later.largestFlame, first.largestFlame * 1.5F);
}

// A particle that flies 4 meters in a second leaves a ribbon of a quarter of a second, one meter long but for the way of one frame, whether a frame lasts longer or shorter than the time between two points.
TEST_F(Emitter3DTest, KeepsATrailForItsLifetimeAtEveryFrameRate) {
    for (const int rate : {20, 30, 60, 144}) {
        const float step = 1.0F / static_cast<float>(rate);
        const auto world = std::make_shared<graphics3d::RenderWorld3D>();
        const std::shared_ptr<ParticleEmitter3D> emitter = fixture.engine().getService<Particles3DPlugin>().makeEmitter({.rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {4.0F, 4.0F}, .direction = {1.0F, 0.0F, 0.0F}, .spread = 0.0F, .trail = {.length = 16, .lifetime = 0.25F, .widthStart = 0.01F}});
        world->addPart(emitter);
        emitter->burst(1);
        for (int frame = 0; frame < rate; ++frame) {
            emitter->update(step);
        }

        // The ribbon lies in the world, far from the quad around the origin that every particle copies.
        world->prepareParts();
        float longest = 0.0F;
        for (const graphics3d::Mesh3D& mesh : world->getInstances().meshes) {
            const math::Box3D box = mesh.getBox();
            longest = box.min.x > 1.0F ? std::max(longest, box.max.x - box.min.x) : longest;
        }

        EXPECT_NEAR(longest, 1.0F, 4.0F * step + 0.1F) << rate << " frames in a second.";
        world->removePart(*emitter);
    }
}

// The arrays of an emitter hold room for its most particles, so its updates, the sort for the camera, its copies and its trails allocate nothing once the world drew it.
TEST_F(Emitter3DTest, AllocatesNothingAsItMovesAndDraws) {
    Particles3DPlugin& plugin = fixture.engine().getService<Particles3DPlugin>();
    const auto world = std::make_shared<graphics3d::RenderWorld3D>();
    const std::shared_ptr<ParticleEmitter3D> emitter = plugin.makeEmitter({.rate = 200.0F, .lifetime = {0.5F, 0.5F}, .trail = {.length = 4}});
    const std::shared_ptr<Trail3D> trail = plugin.makeTrail({.lifetime = 0.3F});
    world->addPart(emitter);
    world->addPart(trail);
    const graphics3d::Camera3D camera;
    for (int step = 0; step < 90; ++step) {
        const auto along = static_cast<float>(step);
        {
            const test::AllocationTracker tracker;
            trail->setPosition({along * 0.1F, 0.0F, 0.0F});
            trail->update(kStep);
            emitter->update(kStep);
            world->seeParts({.world = world, .camera = camera, .viewer = {0.0F, 0.0F, 5.0F + along}});
            world->prepareParts();
            if (step >= 60) {
                EXPECT_EQ(tracker.getTotal(), 0U);
            }
        }

        fixture.frames(1);
    }

    EXPECT_GT(trail->getCount(), 2U);
}

} // namespace haylen::particles3d
