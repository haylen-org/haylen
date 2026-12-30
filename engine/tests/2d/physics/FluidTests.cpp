#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Fluid2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

class Fluid2DTest : public ::testing::Test {
  protected:
    void simulate(float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    void tank(float width, float height, float thickness = 20.0F) {
        const std::shared_ptr<const CollisionShape2D> side = CollisionShape2D::make(CollisionShape2D::Box{{thickness, height}});
        CollisionShape2D::Compound walls;
        walls.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Box{{width + thickness * 2.0F, thickness}}), .position = {0.0F, thickness * 0.5F}});
        walls.children.push_back({.shape = side, .position = {-(width + thickness) * 0.5F, -height * 0.5F}});
        walls.children.push_back({.shape = side, .position = {(width + thickness) * 0.5F, -height * 0.5F}});
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(std::move(walls))}));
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

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{}, backend};
};

TEST_F(Fluid2DTest, SpreadsAndSettlesInsideItsContainer) {
    tank(400.0F, 300.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .maxParticles = 300});
    EXPECT_EQ(fluid.fill({-190.0F, -200.0F, 160.0F, 200.0F}), 300U);
    EXPECT_FALSE(fluid.spawn({0.0F, 0.0F}));
    EXPECT_EQ(fluid.getCount(), 300U);
    simulate(6.0F);

    // The block collapses over the floor between the walls and comes to rest, without passing the floor.
    float left = 1e9F;
    float right = -1e9F;
    for (std::size_t index = 0; index < fluid.getCount(); ++index) {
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

    // The clock of a web page moves in whole milliseconds, so a short step may measure none and a later one shows that the fluid measures its steps.
    int steps = 0;
    while (fluid.getStepTime() <= 0.0F && steps < 1000) {
        world.step(1.0F / 60.0F);
        ++steps;
    }

    EXPECT_GT(fluid.getStepTime(), 0.0F);

    fluid.removeParticle(0);
    EXPECT_EQ(fluid.getCount(), 299U);
    EXPECT_THROW(fluid.removeParticle(500), std::out_of_range);
    fluid.clear();
    EXPECT_EQ(fluid.getCount(), 0U);
    simulate(0.1F);
    EXPECT_THROW(Fluid2D(world, {.radius = 4.0F, .smoothingRadius = 2.0F}), std::invalid_argument);
    EXPECT_THROW(Fluid2D(world, {.friction = -1.0F}), std::invalid_argument);
}

// A particle that rests right on the center of a round solid has no side to leave by, so the pressure of the fluid moves it instead of the solid, and the step goes on.
TEST_F(Fluid2DTest, StepsAParticleThatRestsOnTheCenterOfARoundSolid) {
    PhysicsWorld2D still({.gravity = {0.0F, 0.0F}}, backend);
    static_cast<void>(still.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Circle{20.0F}), .position = {0.0F, -50.0F}}));
    Fluid2D fluid(still, {.radius = 4.0F, .smoothingRadius = 16.0F, .maxParticles = 4});
    ASSERT_TRUE(fluid.spawn({0.0F, -50.0F}));
    for (int step = 0; step < 3; ++step) {
        still.step(1.0F / 60.0F);
    }

    ASSERT_EQ(fluid.getCount(), 1U);
    EXPECT_TRUE(std::isfinite(fluid.getPositions()[0].x) && std::isfinite(fluid.getPositions()[0].y));
}

// A tap spawns several particles at one point in one frame, which spread into a drop instead of staying one particle.
TEST_F(Fluid2DTest, ParticlesSpawnedAtOnePointSpreadApart) {
    PhysicsWorld2D still({.gravity = {0.0F, 0.0F}}, backend);
    Fluid2D fluid(still, {.radius = 4.0F, .smoothingRadius = 16.0F, .maxParticles = 8});
    for (int index = 0; index < 8; ++index) {
        ASSERT_TRUE(fluid.spawn({10.0F, 10.0F}));
    }

    for (int step = 0; step < 60; ++step) {
        still.step(1.0F / 60.0F);
    }

    for (std::size_t index = 0; index < fluid.getCount(); ++index) {
        for (std::size_t other = index + 1; other < fluid.getCount(); ++other) {
            EXPECT_GT(math::Vec2::distance(fluid.getPositions()[index], fluid.getPositions()[other]), 1.0F) << index << " and " << other;
        }
    }
}

TEST_F(Fluid2DTest, RestsWithoutGainingEnergyOrVolume) {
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

TEST_F(Fluid2DTest, SlowTouchesNeverSplash) {
    // A paddle that sinks slowly into still liquid and a floating crate dragged slowly through it only raise the surface by what they displace and the small waves they make, and the liquid calms down once they stop.
    tank(320.0F, 400.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .viscosity = 0.25F, .maxParticles = 2000});
    fluid.fill({-160.0F, -160.0F, 320.0F, 160.0F});
    simulate(3.0F);
    const float surface = getTop(fluid);
    const std::shared_ptr<const CollisionShape2D> box = CollisionShape2D::make(CollisionShape2D::Box{{52.0F, 36.0F}});
    Body2D crate = world.addBody({.shape = box, .material = {.density = 0.4F}, .position = {-70.0F, surface - 24.0F}});
    simulate(2.0F);

    Body2D paddle = world.addBody({.type = Body2D::Type::Kinematic, .shape = box, .position = {100.0F, surface - 24.0F}, .linearVelocity = {0.0F, 40.0F}});
    float top = 0.0F;
    for (int step = 0; step < 120; ++step) {
        crate.setLinearVelocity({40.0F, crate.getLinearVelocity().y});
        world.step(1.0F / 60.0F);
        top = std::min(top, getTop(fluid));
    }

    EXPECT_GT(top, surface - 20.0F);
    EXPECT_LT(std::abs(crate.getAngularVelocity()), 1.0F);

    paddle.setLinearVelocity({});
    simulate(3.0F);
    EXPECT_LT(getFastest(fluid), 40.0F);
    EXPECT_EQ(countOutside(fluid, 320.0F), 0U);
}

TEST_F(Fluid2DTest, FloatsLightBodiesCalmlyAndSinksHeavyOnes) {
    // Many particles push a body at once, and their pushes together never throw it back faster than they hit it, so crates lighter than the liquid float still, lighter ones higher, while a stone denser than the liquid goes to the bottom.
    tank(420.0F, 400.0F);
    Fluid2D fluid(world, {.radius = 4.0F, .smoothingRadius = 16.0F, .viscosity = 0.25F, .maxParticles = 2500});
    fluid.fill({-210.0F, -160.0F, 420.0F, 160.0F});
    simulate(3.0F);
    const float surface = getTop(fluid);
    const std::shared_ptr<const CollisionShape2D> box = CollisionShape2D::make(CollisionShape2D::Box{{52.0F, 36.0F}});
    std::vector<Body2D> crates;
    for (const float density : {0.05F, 0.2F, 0.5F}) {
        crates.push_back(world.addBody({.shape = box, .material = {.density = density}, .position = {-130.0F + static_cast<float>(crates.size()) * 130.0F, surface - 24.0F}}));
    }

    const Body2D stone = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{32.0F, 32.0F}}), .material = {.density = 4.0F}, .position = {-65.0F, surface - 24.0F}});
    simulate(5.0F);

    EXPECT_GT(stone.getPosition().y, -60.0F);
    for (const Body2D& crate : crates) {
        EXPECT_LT(crate.getLinearVelocity().getLength(), 40.0F);
        EXPECT_LT(std::abs(crate.getAngularVelocity()), 1.0F);
        EXPECT_NEAR(crate.getPosition().y, surface, 40.0F);
    }

    EXPECT_LT(crates[0].getPosition().y, crates[2].getPosition().y);
    EXPECT_EQ(countOutside(fluid, 420.0F), 0U);
}

TEST_F(Fluid2DTest, ThinWallsHoldFastParticlesAtEveryStep) {
    // Particles at the top speed cross a wall thinner than themselves within one step, and the collision along their path stops them at every step length.
    for (const float stepSeconds : {1.0F / 30.0F, 1.0F / 60.0F, 1.0F / 120.0F}) {
        PhysicsWorld2D walled{{}, backend};
        CollisionShape2D::Compound walls;
        walls.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Box{{2.0F, 400.0F}}), .position = {-200.0F, -200.0F}});
        walls.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Segment{{200.0F, -400.0F}, {200.0F, 0.0F}})});
        walls.children.push_back({.shape = CollisionShape2D::make(CollisionShape2D::Box{{402.0F, 2.0F}}), .position = {0.0F, 1.0F}});
        static_cast<void>(walled.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(std::move(walls))}));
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

TEST_F(Fluid2DTest, StaysOutOfOneSidedWallsAndSlopes) {
    // Chains hold the liquid on their front side, and particles slide down a slope into the basin.
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Chain{.points = {{-300.0F, -400.0F}, {-300.0F, 0.0F}, {300.0F, 0.0F}, {300.0F, -400.0F}}})}));
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{300.0F, 10.0F}}), .position = {-100.0F, -300.0F}, .rotation = 0.4F}));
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
