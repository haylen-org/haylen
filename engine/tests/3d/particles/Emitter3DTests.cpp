#include <gtest/gtest.h>

#include <cmath>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/particles/Emitter3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::particles3d {

// The emitters of 3D particles: what they emit and when, how particles move and end, and the copies of the batch they draw as.
class Emitter3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] graphics3d::MeshInstance3D addParticles() {
        const graphics3d::Mesh3D quad = graphics3d::Mesh3D::create(fixture.engine().getGraphics(), Emitter3D::makeQuad());
        return world.add({.mesh = quad, .materials = {graphics3d::Material3D::create()}});
    }

    test::EngineFixture fixture;
    graphics3d::RenderWorld3D world;
};

// The rate carries what each update leaves over, so 10 particles a second over 32 steps of a 32nd of a second, which floats hold exactly, emit exactly 10.
TEST_F(Emitter3DTest, EmitsItsRateOverTimeWhateverTheSteps) {
    Emitter3D emitter({.rate = 10.0F, .lifetime = {5.0F, 5.0F}});
    for (int step = 0; step < 32; ++step) {
        emitter.update(1.0F / 32.0F);
    }

    EXPECT_EQ(emitter.getCount(), 10U);
}

// Bursts fire at their times in each cycle, every cycle of a burst that repeats, and again when the cycle loops.
TEST_F(Emitter3DTest, FiresItsBurstsInEveryCycle) {
    Emitter3D emitter({.cycle = Emitter3D::Cycle::Loop, .duration = 1.0F, .rate = 0.0F, .bursts = {{.time = 0.25F, .count = 4, .cycles = 2, .interval = 0.5F}}, .lifetime = {10.0F, 10.0F}});
    emitter.update(0.3F);
    EXPECT_EQ(emitter.getCount(), 4U);
    emitter.update(0.5F);
    EXPECT_EQ(emitter.getCount(), 8U);
    emitter.update(0.5F);
    EXPECT_EQ(emitter.getCount(), 12U);
}

TEST_F(Emitter3DTest, StopsAfterItsDurationOnceAndEndsWhenItsParticlesEnd) {
    Emitter3D emitter({.cycle = Emitter3D::Cycle::Once, .duration = 0.5F, .rate = 20.0F, .lifetime = {0.25F, 0.25F}});
    emitter.update(0.5F);
    EXPECT_TRUE(emitter.isAlive());
    emitter.update(0.5F);
    EXPECT_EQ(emitter.getCount(), 0U);
    EXPECT_FALSE(emitter.isAlive());
}

TEST_F(Emitter3DTest, NeverHoldsMoreThanItsMostParticles) {
    Emitter3D emitter({.maxParticles = 5, .rate = 0.0F, .lifetime = {10.0F, 10.0F}});
    emitter.burst(20);
    EXPECT_EQ(emitter.getCount(), 5U);
}

// Gravity pulls and drag slows each particle by its share of the speed each second.
TEST_F(Emitter3DTest, MovesItsParticlesByGravityAndDrag) {
    Emitter3D emitter({.rate = 0.0F, .lifetime = {10.0F, 10.0F}, .speed = {2.0F, 2.0F}, .gravity = {0.0F, -10.0F, 0.0F}, .drag = 0.5F});
    emitter.burst(1);
    emitter.update(0.1F);

    const float slowing = std::exp(-0.5F * 0.1F);
    const float velocity = (2.0F - 10.0F * 0.1F) * slowing;
    EXPECT_NEAR(emitter.getPositions()[0].y, velocity * 0.1F, 1e-5F);
}

// Two emitters of one seed spawn and move their particles alike, so a replay shows the same effect.
TEST_F(Emitter3DTest, MovesAlikeForTheSameSeed) {
    const Emitter3D::Options options{.rate = 50.0F, .shape = Emitter3D::Shape::Cone, .radius = 1.0F, .lifetime = {1.0F, 2.0F}, .speed = {1.0F, 3.0F}};
    Emitter3D first(options, 7);
    Emitter3D second(options, 7);
    for (int step = 0; step < 10; ++step) {
        first.update(0.05F);
        second.update(0.05F);
    }

    ASSERT_EQ(first.getCount(), second.getCount());
    for (std::size_t index = 0; index < first.getCount(); ++index) {
        EXPECT_EQ(first.getPositions()[index], second.getPositions()[index]);
    }
}

// Each copy places, sizes and turns the quad of its particle, and its tint follows the life of the particle.
TEST_F(Emitter3DTest, WritesEachParticleAsACopyOfTheBatch) {
    const graphics3d::MeshInstance3D instance = addParticles();
    Emitter3D emitter({.rate = 0.0F, .lifetime = {2.0F, 2.0F}, .speed = {0.0F, 0.0F}, .startSize = {1.0F, 1.0F}, .endSize = {3.0F, 3.0F}, .rotation = {0.5F, 0.5F}, .startColor = {1.0F, 0.0F, 0.0F, 1.0F}, .endColor = {0.0F, 0.0F, 1.0F, 0.0F}});
    emitter.position = {1.0F, 2.0F, 3.0F};
    emitter.burst(1);
    emitter.update(1.0F);
    emitter.writeTo(world, instance);

    const graphics3d::Copies3D& batch = world.getBatch(instance).copies;
    ASSERT_EQ(batch.transforms.size(), 1U);
    const math::Mat4& copy = batch.transforms[0];
    EXPECT_NEAR(copy.get(0, 0), std::cos(0.5F) * 2.0F, 1e-5F);
    EXPECT_NEAR(copy.get(1, 0), std::sin(0.5F) * 2.0F, 1e-5F);
    EXPECT_EQ(copy.getTranslation(), (math::Vec3{1.0F, 2.0F, 3.0F}));
    ASSERT_EQ(batch.tints.size(), 1U);
    EXPECT_NEAR(batch.tints[0].r, 0.5F, 1e-5F);
    EXPECT_NEAR(batch.tints[0].a, 0.5F, 1e-5F);
}

// With the eye of the camera, the copies run from the farthest to the nearest, so blended particles cover each other in order.
TEST_F(Emitter3DTest, SortsTheCopiesFromTheFarthestWhenGivenTheEye) {
    const graphics3d::MeshInstance3D instance = addParticles();
    Emitter3D emitter({.rate = 0.0F, .shape = Emitter3D::Shape::Box, .size = {10.0F, 10.0F, 10.0F}, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}});
    emitter.burst(50);
    const math::Vec3 eye{0.0F, 0.0F, 20.0F};
    emitter.writeTo(world, instance, eye);

    const std::vector<math::Mat4>& copies = world.getBatch(instance).copies.transforms;
    for (std::size_t index = 1; index < copies.size(); ++index) {
        EXPECT_GE((copies[index - 1].getTranslation() - eye).getLength(), (copies[index].getTranslation() - eye).getLength() - 1e-4F);
    }
}

// A local emitter keeps its particles relative to itself and moves the instance with it.
TEST_F(Emitter3DTest, MovesTheInstanceWithItInLocalSpace) {
    const graphics3d::MeshInstance3D instance = addParticles();
    Emitter3D emitter({.rate = 0.0F, .space = Emitter3D::Space::Local, .lifetime = {5.0F, 5.0F}, .speed = {0.0F, 0.0F}});
    emitter.burst(1);
    emitter.position = {4.0F, 0.0F, 0.0F};
    emitter.writeTo(world, instance);
    EXPECT_EQ(world.getTransform(instance).getTranslation(), (math::Vec3{4.0F, 0.0F, 0.0F}));
    EXPECT_EQ(world.getBatch(instance).copies.transforms[0].getTranslation(), (math::Vec3{0.0F, 0.0F, 0.0F}));
}

// The arrays of an emitter hold room for its most particles, so its updates and writes allocate nothing once its batch took its first copies.
TEST_F(Emitter3DTest, AllocatesNothingAsItUpdatesAndWrites) {
    const graphics3d::MeshInstance3D instance = addParticles();
    Emitter3D emitter({.rate = 200.0F, .lifetime = {0.5F, 0.5F}});
    for (int step = 0; step < 60; ++step) {
        emitter.update(1.0F / 60.0F);
        emitter.writeTo(world, instance, math::Vec3{0.0F, 0.0F, 5.0F});
    }

    const test::AllocationTracker tracker;
    for (int step = 0; step < 30; ++step) {
        emitter.update(1.0F / 60.0F);
        emitter.writeTo(world, instance, math::Vec3{0.0F, 0.0F, 5.0F});
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(Emitter3DTest, RefusesOptionsOutOfTheirRanges) {
    EXPECT_THROW(Emitter3D({.maxParticles = 0}), std::invalid_argument);
    EXPECT_THROW(Emitter3D({.lifetime = {0.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(Emitter3D({.speed = {2.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(Emitter3D({.angle = 2.0F}), std::invalid_argument);
    EXPECT_THROW(Emitter3D({.bursts = {{.cycles = 2, .interval = 0.0F}}}), std::invalid_argument);
    EXPECT_THROW(Emitter3D({.cycle = Emitter3D::Cycle::Loop, .duration = 0.0F}), std::invalid_argument);
    EXPECT_THROW(Emitter3D({.cycle = Emitter3D::Cycle::Once, .bursts = {{.time = 2.0F}}}), std::invalid_argument);

    Emitter3D emitter({});
    EXPECT_THROW(emitter.update(-1.0F), std::invalid_argument);
}

} // namespace haylen::particles3d
