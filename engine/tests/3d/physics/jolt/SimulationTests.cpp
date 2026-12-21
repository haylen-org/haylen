#include <gtest/gtest.h>

#include <Jolt/Jolt.h>

#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "3d/physics/jolt/Layers.hpp"
#include "3d/physics/jolt/Library.hpp"
#include "3d/physics/jolt/Simulation.hpp"
#include "3d/physics/jolt/StepAllocator.hpp"
#include "haylen/3d/physics/WorldSettings.hpp"
#include "haylen/core/JobSystem.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d::jolt {

// The bodies of these tests come straight from Jolt, since they check the parts of the backend under the bodies of the engine.
class Simulation3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr float kHalfBox = 0.5F;

    void SetUp() override {
        Library::initialize();
    }

    // Adds a ground whose top lies at zero, a hundred meters wide.
    static void addGround(Simulation& simulation) {
        JPH::BoxShapeSettings shape(JPH::Vec3(50.0F, 0.5F, 50.0F));
        shape.SetEmbedded();
        const JPH::BodyCreationSettings ground(shape.Create().Get(), JPH::RVec3(0.0F, -0.5F, 0.0F), JPH::Quat::sIdentity(), JPH::EMotionType::Static, simulation.getLayers().getLayer({}, Layers::Part::Static));
        simulation.getSystem().GetBodyInterface().CreateAndAddBody(ground, JPH::EActivation::DontActivate);
    }

    // Adds a box of one meter whose center lies at the position.
    static JPH::BodyID addBox(Simulation& simulation, JPH::RVec3 position) {
        JPH::BoxShapeSettings shape(JPH::Vec3(kHalfBox, kHalfBox, kHalfBox));
        shape.SetEmbedded();
        const JPH::BodyCreationSettings box(shape.Create().Get(), position, JPH::Quat::sIdentity(), JPH::EMotionType::Dynamic, simulation.getLayers().getLayer({}, Layers::Part::Moving));
        return simulation.getSystem().GetBodyInterface().CreateAndAddBody(box, JPH::EActivation::Activate);
    }

    // Drops a grid of boxes onto the ground, more than a world steps on its threads for.
    static std::vector<JPH::BodyID> addPile(Simulation& simulation) {
        std::vector<JPH::BodyID> boxes;
        for (int layer = 0; layer < 4; ++layer) {
            for (int row = 0; row < 18; ++row) {
                for (int column = 0; column < 18; ++column) {
                    const JPH::RVec3 position(static_cast<float>(column) * 1.5F - 13.0F, 1.0F + static_cast<float>(layer) * 1.5F, static_cast<float>(row) * 1.5F - 13.0F);
                    boxes.push_back(addBox(simulation, position));
                }
            }
        }

        return boxes;
    }

    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
};

TEST_F(Simulation3DTest, LetsABoxRestStillOnAPlane) {
    Simulation simulation({}, nullptr);
    addGround(simulation);
    const JPH::BodyID box = addBox(simulation, JPH::RVec3(0.0F, 2.0F, 0.0F));
    for (int step = 0; step < 180; ++step) {
        const Simulation::StepReport report = simulation.step(kStep);
        ASSERT_FALSE(report.bodyPairsFull || report.contactConstraintsFull);
    }

    const JPH::BodyInterface& bodies = simulation.getSystem().GetBodyInterface();
    EXPECT_NEAR(bodies.GetPosition(box).GetY(), kHalfBox, 0.02F);
    EXPECT_LT(bodies.GetLinearVelocity(box).Length(), 0.01F);
    EXPECT_FALSE(bodies.IsActive(box));
    EXPECT_EQ(simulation.getStats().bodies, 2);
    EXPECT_EQ(simulation.getStats().activeBodies, 0);
}

TEST_F(Simulation3DTest, StepsAPileOnTheWorkersOfTheEngineTheSameWayEveryRun) {
    if (jobs.getWorkerCount() == 0) {
        GTEST_SKIP() << "This platform runs no worker besides the thread of the frames.";
    }

    const WorldSettings settings{.threads = 4};
    std::vector<std::uint64_t> hashes;
    for (int run = 0; run < 2; ++run) {
        Simulation simulation(settings, &jobs);
        addGround(simulation);
        const std::vector<JPH::BodyID> boxes = addPile(simulation);
        static_cast<void>(simulation.step(kStep));
        EXPECT_EQ(simulation.getStats().stepThreads, 4);
        for (int step = 0; step < 90; ++step) {
            static_cast<void>(simulation.step(kStep));
        }

        const JPH::BodyInterface& bodies = simulation.getSystem().GetBodyInterface();
        for (const JPH::BodyID& box : boxes) {
            ASSERT_GT(bodies.GetPosition(box).GetY(), kHalfBox - 0.05F);
        }

        hashes.push_back(simulation.computeStateHash());
    }

    EXPECT_EQ(hashes[0], hashes[1]);
}

TEST_F(Simulation3DTest, StepsABoxThatStaysAwakeWithoutAllocating) {
    Simulation simulation(WorldSettings{.sleepEnabled = false}, nullptr);
    addGround(simulation);
    addBox(simulation, JPH::RVec3(0.0F, 1.0F, 0.0F));
    for (int step = 0; step < 60; ++step) {
        static_cast<void>(simulation.step(kStep));
    }

    const test::AllocationTracker tracker;
    for (int step = 0; step < 10; ++step) {
        static_cast<void>(simulation.step(kStep));
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(simulation.getStats().activeBodies, 1);
}

// Boxes that fall, hit the ground and topple leave the bounds of their nodes in the broad phase, which rebuilds its trees in most steps in the buffers it made when the world started.
TEST_F(Simulation3DTest, StepsAPileOfMovingBoxesWithoutAllocating) {
    Simulation simulation(WorldSettings{.sleepEnabled = false}, nullptr);
    addGround(simulation);
    for (int index = 0; index < 40; ++index) {
        addBox(simulation, JPH::RVec3(static_cast<float>(index % 5) * 1.2F - 2.4F, 1.0F + static_cast<float>(index / 5) * 1.5F, static_cast<float>(index % 3) * 0.3F));
    }

    static_cast<void>(simulation.step(kStep));
    const test::AllocationTracker tracker;
    for (int step = 0; step < 180; ++step) {
        static_cast<void>(simulation.step(kStep));
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(simulation.getStats().activeBodies, 40);
}

// A ray down through a box above the ground finds the box with a filter that takes its category, and the ground below it with one that does not.
TEST_F(Simulation3DTest, FindsWithAQueryOnlyTheBodiesWhoseCategoryItsMaskTakes) {
    Simulation simulation({}, nullptr);
    addGround(simulation);
    JPH::BoxShapeSettings shape(JPH::Vec3(0.5F, 0.5F, 0.5F));
    shape.SetEmbedded();
    const JPH::ObjectLayer crates = simulation.getLayers().getLayer({.category = 1U << 4}, Layers::Part::Static);
    const JPH::BodyCreationSettings crate(shape.Create().Get(), JPH::RVec3(0.0F, 2.0F, 0.0F), JPH::Quat::sIdentity(), JPH::EMotionType::Static, crates);
    simulation.getSystem().GetBodyInterface().CreateAndAddBody(crate, JPH::EActivation::DontActivate);

    const math::Ray3D ray{.origin = {0.0F, 10.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 20.0F};
    const std::optional<physics3d::Simulation::Hit> crateHit = simulation.castRay(ray, physics3d::Simulation::Collect::Closest, {.mask = 1U << 4});
    ASSERT_TRUE(crateHit);
    EXPECT_NEAR(crateHit->fraction * 20.0F, 7.5F, 1.0e-3F);
    const std::optional<physics3d::Simulation::Hit> groundHit = simulation.castRay(ray, physics3d::Simulation::Collect::Closest, {.mask = ~(1U << 4)});
    ASSERT_TRUE(groundHit);
    EXPECT_NEAR(groundHit->fraction * 20.0F, 10.0F, 1.0e-3F);
}

// A step that needs more than the block runs on memory it allocates for the rest, and the block then grows to hold all that the step needed.
TEST_F(Simulation3DTest, GrowsTheTemporaryMemoryToWhatAStepNeeded) {
    StepAllocator allocator(256);
    void* inside = allocator.Allocate(128);
    void* beyond = allocator.Allocate(1024);
    allocator.Free(beyond, 1024);
    allocator.Free(inside, 128);
    EXPECT_EQ(allocator.getPeak(), 1152U);

    allocator.fit();
    EXPECT_EQ(allocator.getSize(), 1152U);
    const test::AllocationTracker tracker;
    inside = allocator.Allocate(128);
    beyond = allocator.Allocate(1024);
    allocator.Free(beyond, 1024);
    allocator.Free(inside, 128);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// The contacts of a step take the size of the largest kind for every contact that the world may solve, so a world with room for many contacts works in a block sized from its limits from its first step on.
TEST_F(Simulation3DTest, SizesTheTemporaryMemoryFromTheLimitsOfTheWorld) {
    Simulation simulation(WorldSettings{.sleepEnabled = false, .maxContactConstraints = 65536}, nullptr);
    addGround(simulation);
    for (int index = 0; index < 40; ++index) {
        addBox(simulation, JPH::RVec3(static_cast<float>(index % 5) * 1.2F - 2.4F, 1.0F + static_cast<float>(index / 5) * 1.5F, static_cast<float>(index % 3) * 0.3F));
    }

    const std::size_t size = simulation.getStats().temporaryMemory;
    for (int step = 0; step < 60; ++step) {
        static_cast<void>(simulation.step(kStep));
    }

    EXPECT_EQ(simulation.getStats().temporaryMemory, size);
    EXPECT_LE(simulation.getStats().temporaryMemoryPeak, size);
}

} // namespace haylen::physics3d::jolt
