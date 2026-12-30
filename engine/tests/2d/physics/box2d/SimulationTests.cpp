#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "2d/physics/box2d/Simulation2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d::box2d {

class Simulation2DTest : public ::testing::Test {
  protected:
    static void simulate(PhysicsWorld2D& world, float seconds) {
        for (int step = 0; step < static_cast<int>(seconds * 60.0F); ++step) {
            world.step(1.0F / 60.0F);
        }
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
        return CollisionShape2D::make(CollisionShape2D::Box{size});
    }

    std::shared_ptr<Backend2D> backend = std::make_shared<Backend2D>();
};

TEST_F(Simulation2DTest, ThreadedStepsMatchSingleThreadedSteps) {
    // Box2D gives the same result on any number of threads, so two runs of a world large enough to use its threads hash alike.
    test::EngineFixture fixture;
    std::vector<std::uint64_t> hashes;
    for (const int threads : {1, 4}) {
        PhysicsWorld2D world({.threads = threads}, backend, &fixture.engine().getJobs());
        EXPECT_EQ(world.getThreads(), threads);
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({3000.0F, 40.0F}), .position = {0.0F, 400.0F}}));
        const std::shared_ptr<const CollisionShape2D> crate = box({20.0F, 20.0F});
        for (int index = 0; index < Backend2D::kParallelBodies + 200; ++index) {
            static_cast<void>(world.addBody({.shape = crate, .position = {static_cast<float>(index % 40) * 30.0F - 600.0F, 360.0F - static_cast<float>(index / 40) * 22.0F}, .rotation = static_cast<float>(index) * 0.1F}));
        }

        simulate(world, 1.0F);
        hashes.push_back(world.computeStateHash());
    }

    EXPECT_EQ(hashes[0], hashes[1]);
    EXPECT_THROW(PhysicsWorld2D({.threads = 2}, backend), std::invalid_argument);
    EXPECT_THROW(PhysicsWorld2D({.threads = 0}, backend), std::invalid_argument);
}

TEST_F(Simulation2DTest, ReportsWhenBox2DHoldsTooManyWorlds) {
    std::vector<std::unique_ptr<PhysicsWorld2D>> worlds;
    EXPECT_THROW(for (int index = 0; index < 1000; ++index) { worlds.push_back(std::make_unique<PhysicsWorld2D>(WorldSettings2D{}, backend)); }, std::runtime_error);

    // A world that goes makes room for another one.
    worlds.pop_back();
    EXPECT_NO_THROW(worlds.push_back(std::make_unique<PhysicsWorld2D>(WorldSettings2D{}, backend)));
}

} // namespace haylen::physics2d::box2d
