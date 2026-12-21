#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

class FluidTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    void tank(float width, float height, float thickness = 20.0F) {
        Body2D walls = world.createBody({.type = Body2D::Type::Static});
        walls.addBox({width + thickness * 2.0F, thickness}, {.offset = {0.0F, thickness * 0.5F}});
        walls.addBox({thickness, height}, {.offset = {-(width + thickness) * 0.5F, -height * 0.5F}});
        walls.addBox({thickness, height}, {.offset = {(width + thickness) * 0.5F, -height * 0.5F}});
    }

    // Returns the number of particles outside a tank of this width whose floor is at zero.
    static std::size_t countOutside(const Fluid2D& fluid, float width) {
        return static_cast<std::size_t>(std::count_if(fluid.getPositions().begin(), fluid.getPositions().end(), [width](math::Vec2 position) { return position.y > 0.0F || std::abs(position.x) > width * 0.5F; }));
    }

    static float getFastest(const Fluid2D& fluid) {
        float fastest = 0.0F;
        for (const math::Vec2 velocity : fluid.getVelocities()) {
            fastest = std::max(fastest, velocity.getLength());
        }

        return fastest;
    }

    static float getTop(const Fluid2D& fluid) {
        float top = 0.0F;
        for (const math::Vec2 position : fluid.getPositions()) {
            top = std::min(top, position.y);
        }

        return top;
    }

    PhysicsWorld2D world;
};

TEST_F(FluidTest, SpreadsAndSettlesInsideItsContainer) {
    tank(400.0F, 300.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .maxParticles = 300});
    EXPECT_EQ(fluid.fill({-190.0F, -200.0F, 160.0F, 200.0F}), 300U);
    EXPECT_FALSE(fluid.spawn({0.0F, 0.0F}));
    EXPECT_EQ(fluid.size(), 300U);
    simulate(6.0F);

    // The block collapses over the floor between the walls and comes to rest, without passing the floor.
    float left = 1e9F;
    float right = -1e9F;
    for (std::size_t index = 0; index < fluid.size(); ++index) {
        const math::Vec2 position = fluid.getPositions()[index];
        EXPECT_GT(position.x, -200.0F);
        EXPECT_LT(position.x, 200.0F);
        EXPECT_LT(position.y, 0.5F);
        EXPECT_GT(position.y, -150.0F);
        EXPECT_LT(fluid.getVelocities()[index].getLength(), 120.0F);
        left = std::min(left, position.x);
        right = std::max(right, position.x);
    }

    EXPECT_GT(right - left, 330.0F);
    EXPECT_GE(fluid.getStepMilliseconds(), 0.0F);

    fluid.remove(0);
    EXPECT_EQ(fluid.size(), 299U);
    EXPECT_THROW(fluid.remove(500), std::out_of_range);
    fluid.clear();
    EXPECT_EQ(fluid.size(), 0U);
    simulate(0.1F);
    EXPECT_THROW(Fluid2D(world, {.radius = 4.0F, .smoothingRadius = 2.0F}), std::invalid_argument);
    EXPECT_THROW(Fluid2D(world, {.friction = -1.0F}), std::invalid_argument);
}

// A particle that rests right on the center of a round solid has no side to leave by, so the pressure of the fluid moves it instead of the solid, and the step goes on.
TEST_F(FluidTest, StepsAParticleThatRestsOnTheCenterOfARoundSolid) {
    PhysicsWorld2D still({.gravity = {0.0F, 0.0F}});
    Body2D ball = still.createBody({.type = Body2D::Type::Static, .position = {0.0F, -50.0F}});
    ball.addCircle(20.0F);
    Fluid2D fluid(still, {.radius = 4.0F, .smoothingRadius = 16.0F, .maxParticles = 4});
    ASSERT_TRUE(fluid.spawn({0.0F, -50.0F}));
    for (int step = 0; step < 3; ++step) {
        still.step(1.0F / 60.0F);
    }

    ASSERT_EQ(fluid.size(), 1U);
    EXPECT_TRUE(std::isfinite(fluid.getPositions()[0].x) && std::isfinite(fluid.getPositions()[0].y));
}

TEST_F(FluidTest, FloatsLightBodiesAndSinksHeavyOnes) {
    // Particles push the bodies they hit, so a crate lighter than the liquid floats on it and a denser one goes to the bottom.
    tank(300.0F, 400.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .density = 1.0F, .maxParticles = 2000});
    fluid.fill({-150.0F, -220.0F, 300.0F, 220.0F});
    simulate(2.0F);
    float surface = 0.0F;
    for (const math::Vec2 position : fluid.getPositions()) {
        surface = std::min(surface, position.y);
    }

    Body2D cork = world.createBody({.position = {-70.0F, surface - 60.0F}});
    cork.addBox({48.0F, 32.0F}, {.density = 0.3F});
    Body2D stone = world.createBody({.position = {70.0F, surface - 60.0F}});
    stone.addBox({32.0F, 32.0F}, {.density = 4.0F});
    simulate(4.0F);

    EXPECT_LT(cork.getPosition().y, surface + 25.0F);
    EXPECT_GT(stone.getPosition().y, -60.0F);
}

TEST_F(FluidTest, RestsWithoutGainingEnergyOrVolume) {
    // A deep tank settles and stays still: the bottom holds the weight of the column without squeezing the liquid to half its depth, and no particle is thrown out through the floor.
    tank(300.0F, 400.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .viscosity = 0.25F, .maxParticles = 2000});
    const std::size_t added = fluid.fill({-150.0F, -200.0F, 300.0F, 200.0F});
    const float depth = static_cast<float>(added) * 64.0F / 300.0F;

    for (int second = 0; second < 6; ++second) {
        simulate(1.0F);
        ASSERT_EQ(countOutside(fluid, 300.0F), 0U) << "Second " << second;
    }

    EXPECT_LT(getFastest(fluid), 15.0F);
    EXPECT_LT(getTop(fluid), -depth * 0.85F);
}

TEST_F(FluidTest, SlowTouchesNeverSplash) {
    // A paddle that sinks slowly into still liquid and a floating crate dragged slowly through it only raise the surface by what they displace and the small waves they make, and the liquid calms down once they stop.
    tank(320.0F, 400.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .viscosity = 0.25F, .maxParticles = 2000});
    fluid.fill({-160.0F, -160.0F, 320.0F, 160.0F});
    simulate(3.0F);
    const float surface = getTop(fluid);
    Body2D crate = world.createBody({.position = {-70.0F, surface - 24.0F}});
    crate.addBox({52.0F, 36.0F}, {.density = 0.4F});
    simulate(2.0F);

    Body2D paddle = world.createBody({.type = Body2D::Type::Kinematic, .position = {100.0F, surface - 24.0F}, .velocity = {0.0F, 40.0F}});
    paddle.addBox({52.0F, 36.0F});
    float top = 0.0F;
    for (int step = 0; step < 120; ++step) {
        crate.setVelocity({40.0F, crate.getVelocity().y});
        world.step(1.0F / 60.0F);
        top = std::min(top, getTop(fluid));
    }

    EXPECT_GT(top, surface - 20.0F);
    EXPECT_LT(std::abs(crate.getAngularVelocity()), 1.0F);

    paddle.setVelocity({});
    simulate(3.0F);
    EXPECT_LT(getFastest(fluid), 40.0F);
    EXPECT_EQ(countOutside(fluid, 320.0F), 0U);
}

TEST_F(FluidTest, FloatsVeryLightBodiesCalmly) {
    // Many particles push a light body at once, and their pushes together never throw it back faster than they hit it, so crates far lighter than the liquid float still, lighter ones higher.
    tank(420.0F, 400.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .viscosity = 0.25F, .maxParticles = 2500});
    fluid.fill({-210.0F, -160.0F, 420.0F, 160.0F});
    simulate(3.0F);
    const float surface = getTop(fluid);
    std::vector<Body2D> crates;
    for (const float density : {0.05F, 0.2F, 0.5F}) {
        Body2D crate = world.createBody({.position = {-130.0F + static_cast<float>(crates.size()) * 130.0F, surface - 24.0F}});
        crate.addBox({52.0F, 36.0F}, {.density = density});
        crates.push_back(crate);
    }

    simulate(5.0F);

    for (const Body2D& crate : crates) {
        EXPECT_LT(crate.getVelocity().getLength(), 40.0F);
        EXPECT_LT(std::abs(crate.getAngularVelocity()), 1.0F);
        EXPECT_NEAR(crate.getPosition().y, surface, 40.0F);
    }

    EXPECT_LT(crates[0].getPosition().y, crates[2].getPosition().y);
    EXPECT_EQ(countOutside(fluid, 420.0F), 0U);
}

TEST_F(FluidTest, ThinWallsHoldFastParticlesAtEveryStep) {
    // Particles at the top speed cross a wall thinner than themselves within one step, and the collision along their path stops them at every step length.
    for (const float stepSeconds : {1.0F / 30.0F, 1.0F / 60.0F, 1.0F / 120.0F}) {
        PhysicsWorld2D walled;
        Body2D walls = walled.createBody({.type = Body2D::Type::Static});
        walls.addBox({2.0F, 400.0F}, {.offset = {-200.0F, -200.0F}});
        walls.addSegment({200.0F, -400.0F}, {200.0F, 0.0F});
        walls.addBox({402.0F, 2.0F}, {.offset = {0.0F, 1.0F}});
        Fluid2D fluid(walled, {.radius = 4.0F, .smoothingRadius = 16.0F, .maxParticles = 200});
        for (int index = 0; index < 40; ++index) {
            const float y = -20.0F - static_cast<float>(index) * 9.0F;
            fluid.spawn({0.0F, y}, {index % 2 == 0 ? -3000.0F : 3000.0F, 0.0F});
            fluid.spawn({static_cast<float>(index) * 9.0F - 180.0F, -360.0F}, {0.0F, 3000.0F});
        }

        for (float time = 0.0F; time < 1.0F; time += stepSeconds) {
            walled.step(stepSeconds);
        }

        EXPECT_EQ(countOutside(fluid, 400.0F), 0U) << "Step " << stepSeconds;
    }
}

TEST_F(FluidTest, StaysOutOfOneSidedWallsAndSlopes) {
    // Chains hold the liquid on their front side, and particles slide down a slope into the basin.
    Body2D basin = world.createBody({.type = Body2D::Type::Static});
    basin.addChain(std::vector<math::Vec2>{{-300.0F, -400.0F}, {-300.0F, 0.0F}, {300.0F, 0.0F}, {300.0F, -400.0F}}, false);
    Body2D slope = world.createBody({.type = Body2D::Type::Static, .position = {-100.0F, -300.0F}, .rotation = 0.4F});
    slope.addBox({300.0F, 10.0F});
    Fluid2D fluid(world, {.maxParticles = 800});
    fluid.fill({-200.0F, -460.0F, 160.0F, 120.0F});
    simulate(4.0F);

    for (const math::Vec2 position : fluid.getPositions()) {
        EXPECT_GT(position.x, -300.0F);
        EXPECT_LT(position.x, 300.0F);
        EXPECT_LT(position.y, 0.5F);
    }
}

} // namespace haylen::physics2d
