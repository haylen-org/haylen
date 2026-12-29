#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends3D.hpp"

namespace haylen::navigation3d {

// Steps crowds on baked floors: many agents that cross a plaza, the same steps on one thread and on many, agents that go around an obstacle that moves and that cross links by their kind.
class Crowd3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 0.1F;

    static void addFloor(SourceGeometry3D& source, float side) {
        const float half = side * 0.5F;
        const std::vector<math::Vec3> corners{{-half, 0.0F, -half}, {-half, 0.0F, half}, {half, 0.0F, half}, {half, 0.0F, -half}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        source.addMesh(corners, indices);
    }

    static void addWall(SourceGeometry3D& source, math::Vec3 center, math::Vec3 halfExtents) {
        source.addBox({.center = center, .rotation = math::Quat::identity(), .halfExtents = halfExtents});
    }

    [[nodiscard]] static NavMesh3D plaza(bool obstacles = false) {
        SourceGeometry3D source;
        addFloor(source, 140.0F);
        for (int pillar = 0; pillar < 5; ++pillar) {
            addWall(source, {0.0F, 1.5F, -36.0F + static_cast<float>(pillar) * 18.0F}, {1.5F, 1.5F, 1.5F});
        }

        NavMeshSettings3D settings;
        settings.agentRadius = 0.4F;
        settings.obstacles = obstacles;
        settings.tileSize = obstacles ? 19.2F : 32.0F;
        return NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, settings);
    }

    // Places agents on a tight grid on the left of the plaza, each heading for its own place on a grid of two meters on the right. The agents in front go farthest, and the agents that arrived leave gaps wide enough for the others to pass.
    static std::vector<Crowd3D::AgentId> fillPlaza(Crowd3D& crowd, int count) {
        std::vector<Crowd3D::AgentId> ids;
        const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(count))));
        for (int index = 0; index < count; ++index) {
            const int column = index % columns;
            const int row = index / columns;
            const math::Vec3 start{-68.0F + static_cast<float>(column) * 1.3F, 0.0F, -20.0F + static_cast<float>(row) * 1.3F};
            const math::Vec3 target{4.0F + static_cast<float>(column) * 2.0F, 0.0F, -31.0F + static_cast<float>(row) * 2.0F};
            const Crowd3D::AgentId id = crowd.addAgent({.position = start, .radius = 0.4F, .maxSpeed = 3.5F});
            EXPECT_TRUE(crowd.setTarget(id, target));
            ids.push_back(id);
        }

        return ids;
    }

    [[nodiscard]] static std::size_t countArrived(const Crowd3D& crowd, const std::vector<Crowd3D::AgentId>& ids, float within) {
        std::size_t arrived = 0;
        for (const Crowd3D::AgentId id : ids) {
            const std::optional<math::Vec3> target = crowd.getTarget(id);
            if (target && math::Vec3::distance(crowd.getPosition(id), *target) < within) {
                ++arrived;
            }
        }

        return arrived;
    }
};

TEST_F(Crowd3DTest, CrossesAPlazaWithThreeHundredAgentsWithoutAllocatingAsItSteps) {
    test::EngineFixture fixture;
    const NavMesh3D mesh = plaza();
    Crowd3D crowd(mesh, {.maxAgents = 300, .maxAgentRadius = 0.4F});
    const std::vector<Crowd3D::AgentId> ids = fillPlaza(crowd, 300);
    core::JobSystem& jobs = fixture.engine().getJobs();

    for (int step = 0; step < 20; ++step) {
        crowd.step(kStep, &jobs);
    }

    // Once every agent has its path, a step on one thread allocates nothing, and over the job system only the shares of the job system allocate, the same in every step.
    {
        const test::AllocationTracker tracker;
        crowd.step(kStep, nullptr);
        EXPECT_EQ(tracker.getTotal(), 0U);
    }
    std::size_t earlier = 0;
    {
        const test::AllocationTracker tracker;
        crowd.step(kStep, &jobs);
        earlier = tracker.getTotal();
    }
    for (int step = 0; step < 50; ++step) {
        crowd.step(kStep, &jobs);
    }
    {
        const test::AllocationTracker tracker;
        crowd.step(kStep, &jobs);
        EXPECT_LE(tracker.getTotal(), earlier);
    }

    // The longest walk, about 100 meters at 3.5 meters a second, takes 30 seconds alone, and the whole crowd, which queues into the gaps between the agents that arrived, gets there within three times that.
    int steps = 70;
    for (; steps < 900 && countArrived(crowd, ids, 1.0F) < ids.size(); ++steps) {
        crowd.step(kStep, &jobs);
    }

    for (const Crowd3D::AgentId id : ids) {
        EXPECT_EQ(crowd.getState(id), Crowd3D::AgentState::Walking);
        EXPECT_TRUE(crowd.getPosition(id).isFinite());
    }
    EXPECT_EQ(countArrived(crowd, ids, 1.0F), ids.size());
    EXPECT_LT(steps, 900);
}

TEST_F(Crowd3DTest, StepsTheSameOnOneThreadAsOnMany) {
    test::EngineFixture fixture;
    const NavMesh3D mesh = plaza();
    Crowd3D serial(mesh, {.maxAgents = 300});
    Crowd3D parallel(mesh, {.maxAgents = 300});
    fillPlaza(serial, 300);
    fillPlaza(parallel, 300);

    for (int step = 0; step < 120; ++step) {
        serial.step(kStep, nullptr);
        parallel.step(kStep, &fixture.engine().getJobs());
    }

    std::vector<float> serialPositions(serial.getAgentCount() * 3);
    std::vector<float> parallelPositions(parallel.getAgentCount() * 3);
    serial.readPositions(serialPositions);
    parallel.readPositions(parallelPositions);
    EXPECT_EQ(serialPositions, parallelPositions);
}

TEST_F(Crowd3DTest, PartsADenseCrowdAroundItsNearestNeighbors) {
    // Two hundred agents stand closer together than their sizes allow, with far more agents in the range of each one than it has neighbors. Every one of them moves away from those next to it, on whichever side of the crowd they stand, until their bodies no longer overlap by more than a tenth.
    const NavMesh3D mesh = plaza();
    constexpr float kRadius = 0.4F;
    Crowd3D crowd(mesh, {.maxAgents = 200, .maxAgentRadius = kRadius});
    std::vector<math::Vec3> places;
    for (int index = 0; index < 200; ++index) {
        const math::Vec3 place{-40.0F + static_cast<float>(index % 20) * 0.6F, 0.0F, -5.0F + static_cast<float>(index / 20) * 0.6F};
        static_cast<void>(crowd.addAgent({.position = place, .radius = kRadius}));
    }

    for (int step = 0; step < 100; ++step) {
        crowd.step(kStep, nullptr);
    }

    for (const Crowd3D::AgentId id : crowd.getAgents()) {
        places.push_back(crowd.getPosition(id));
    }

    float closest = std::numeric_limits<float>::max();
    for (std::size_t first = 0; first < places.size(); ++first) {
        for (std::size_t second = first + 1; second < places.size(); ++second) {
            closest = std::min(closest, math::Vec3::distance(places[first], places[second]));
        }
    }

    EXPECT_GT(closest, kRadius * 2.0F * 0.9F);
}

TEST_F(Crowd3DTest, KeepsWalkingTowardTheGoalAlongAStablePath) {
    const NavMesh3D mesh = plaza();
    Crowd3D crowd(mesh);
    const Crowd3D::AgentId id = crowd.addAgent({.position = {-20.0F, 0.0F, -36.0F}});
    const math::Vec3 goal{20.0F, 0.0F, -36.0F};
    ASSERT_TRUE(crowd.setTarget(id, goal));

    // A lone agent around a pillar gets closer to its goal at every step, and the path from where it stands keeps the same turns.
    const NavMesh3D::Path first = mesh.findPath(crowd.getPosition(id), goal);
    ASSERT_EQ(first.status, NavMesh3D::Path::Status::Complete);
    ASSERT_GE(first.points.size(), 3U);
    float distance = math::Vec3::distance(crowd.getPosition(id), goal);
    for (int step = 0; step < 200 && distance > 0.3F; ++step) {
        crowd.step(kStep);
        const float next = math::Vec3::distance(crowd.getPosition(id), goal);
        EXPECT_LE(next, distance + 1e-4F);
        distance = next;
    }

    EXPECT_LT(distance, 0.3F);
    EXPECT_EQ(mesh.findPath({-20.0F, 0.0F, -36.0F}, goal).points, first.points);
}

TEST_F(Crowd3DTest, GoesAroundAnObstacleWhoseTilesRebuildAsItMoves) {
    test::EngineFixture fixture;
    core::JobSystem& jobs = fixture.engine().getJobs();
    auto mesh = std::make_shared<NavMesh3D>(plaza(true));
    Crowd3D crowd(*mesh, {.maxAgents = 20});
    std::vector<Crowd3D::AgentId> ids;
    for (int index = 0; index < 20; ++index) {
        const float z = -4.0F + static_cast<float>(index % 5) * 2.0F;
        const float x = -30.0F - static_cast<float>(index / 5) * 2.0F;
        ids.push_back(crowd.addAgent({.position = {x, 0.0F, z}, .radius = 0.4F}));
        crowd.setTarget(ids.back(), {x + 60.0F, 0.0F, z});
    }

    // A truck parks across the way until the first rows of agents reached it, and then rolls on to the right side of the plaza, where nobody walks yet.
    const NavObstacle3D parked = NavObstacle3D::box({-10.0F, 1.0F, 0.0F}, {1.5F, 1.0F, 6.0F});
    const NavObstacle3D moved = NavObstacle3D::box({15.0F, 1.0F, 0.0F}, {1.5F, 1.0F, 6.0F});
    const std::uint32_t truck = mesh->addObstacle(parked);
    bool rolled = false;
    for (int frame = 0; frame < 600 && countArrived(crowd, ids, 1.0F) < ids.size(); ++frame) {
        if (!rolled && frame == 80) {
            mesh->setObstacle(truck, moved);
            rolled = true;
        }

        mesh->update(&jobs);
        crowd.step(kStep, &jobs);
        fixture.frames(1);

        // Once the tiles of the truck are in place, no agent stands on it.
        const NavObstacle3D& where = rolled ? moved : parked;
        for (const Crowd3D::AgentId id : ids) {
            const math::Vec3 position = crowd.getPosition(id);
            const bool inside = std::fabs(position.x - where.position.x) < where.halfExtents.x && std::fabs(position.z - where.position.z) < where.halfExtents.z;
            EXPECT_FALSE(mesh->isUpToDate() && inside) << "Agent " << id << " stands on the truck at frame " << frame << ".";
        }
    }

    EXPECT_EQ(countArrived(crowd, ids, 1.0F), ids.size());
}

TEST_F(Crowd3DTest, CrossesLinksByTheirKindAndReportsEachEntry) {
    SourceGeometry3D source;
    addFloor(source, 40.0F);
    addWall(source, {0.0F, 1.5F, 0.0F}, {0.25F, 1.5F, 20.0F});
    source.addLink({.start = {-1.0F, 0.0F, -10.0F}, .end = {1.0F, 0.0F, -10.0F}, .kind = NavLink3D::Kind::Teleport});
    source.addLink({.start = {-1.0F, 0.0F, 0.0F}, .end = {1.0F, 0.0F, 0.0F}, .kind = NavLink3D::Kind::Ladder});
    source.addLink({.start = {-1.0F, 0.0F, 10.0F}, .end = {1.0F, 0.0F, 10.0F}, .kind = NavLink3D::Kind::Jump});
    NavMeshSettings3D settings;
    settings.agentRadius = 0.4F;
    const NavMesh3D mesh = NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, settings);
    Crowd3D crowd(mesh);

    const Crowd3D::AgentId teleporting = crowd.addAgent({.position = {-6.0F, 0.0F, -10.0F}});
    const Crowd3D::AgentId climbing = crowd.addAgent({.position = {-6.0F, 0.0F, 0.0F}, .climbSpeed = 0.5F});
    const Crowd3D::AgentId waiting = crowd.addAgent({.position = {-6.0F, 0.0F, 10.0F}, .linkTraversal = Crowd3D::LinkTraversal::Manual});
    crowd.setTarget(teleporting, {6.0F, 0.0F, -10.0F});
    crowd.setTarget(climbing, {6.0F, 0.0F, 0.0F});
    crowd.setTarget(waiting, {6.0F, 0.0F, 10.0F});

    std::vector<Crowd3D::LinkEntry> entries;
    int climbSteps = 0;
    for (int step = 0; step < 100; ++step) {
        crowd.step(kStep);
        entries.insert(entries.end(), crowd.getLinkEntries().begin(), crowd.getLinkEntries().end());
        climbSteps += crowd.getState(climbing) == Crowd3D::AgentState::OnLink ? 1 : 0;
    }

    ASSERT_EQ(entries.size(), 3U);
    EXPECT_EQ(entries[0].kind, NavLink3D::Kind::Teleport);
    EXPECT_EQ(entries[0].agent, teleporting);
    EXPECT_GT(crowd.getPosition(teleporting).x, 5.0F);

    // A ladder of two meters at half a meter a second takes four seconds besides the walk to its start.
    EXPECT_GE(climbSteps, 40);
    EXPECT_GT(crowd.getPosition(climbing).x, 5.0F);

    // A manual crossing waits at the start of the link until the app lets it go.
    EXPECT_EQ(crowd.getState(waiting), Crowd3D::AgentState::OnLink);
    EXPECT_LT(crowd.getPosition(waiting).x, 0.0F);
    EXPECT_TRUE(crowd.completeLink(waiting));
    for (int step = 0; step < 60; ++step) {
        crowd.step(kStep);
    }
    EXPECT_GT(crowd.getPosition(waiting).x, 5.0F);
}

TEST_F(Crowd3DTest, KeepsIdsOfRemovedAgentsFromNamingNewOnes) {
    const NavMesh3D mesh = plaza();
    Crowd3D crowd(mesh, {.maxAgents = 2});
    const Crowd3D::AgentId first = crowd.addAgent({.position = {-10.0F, 0.0F, 0.0F}});
    EXPECT_TRUE(crowd.removeAgent(first));
    const Crowd3D::AgentId second = crowd.addAgent({.position = {-10.0F, 0.0F, 0.0F}});
    EXPECT_NE(first, second);
    EXPECT_FALSE(crowd.hasAgent(first));
    EXPECT_TRUE(crowd.hasAgent(second));

    crowd.addAgent({.position = {-12.0F, 0.0F, 0.0F}});
    try {
        crowd.addAgent({.position = {-14.0F, 0.0F, 0.0F}});
        FAIL() << "A full crowd took another agent.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The crowd is full with its 2 agents, the \"maxAgents\" it was made with.");
    }
}

// An agent whose top speed drops on its way slows down and still goes to its target, and one that takes a filter keeps its other values.
TEST_F(Crowd3DTest, ChangesTheValuesOfAnAgentOnItsWay) {
    const NavMesh3D mesh = plaza();
    Crowd3D crowd(mesh);
    const Crowd3D::AgentId id = crowd.addAgent({.position = {-20.0F, 0.0F, 30.0F}, .radius = 0.4F, .maxSpeed = 4.0F});
    ASSERT_TRUE(crowd.setTarget(id, {20.0F, 0.0F, 30.0F}));
    for (int step = 0; step < 30; ++step) {
        crowd.step(kStep);
    }
    EXPECT_GT(crowd.getVelocity(id).getLength(), 4.0F * 0.9F);

    const math::Vec3 place = crowd.getPosition(id);
    Crowd3D::AgentOptions options = crowd.getAgentOptions(id);
    options.maxSpeed = 1.0F;
    crowd.setAgent(id, options);
    EXPECT_EQ(crowd.getPosition(id), place);
    EXPECT_TRUE(crowd.getTarget(id).has_value());
    for (int step = 0; step < 30; ++step) {
        crowd.step(kStep);
    }
    EXPECT_NEAR(crowd.getVelocity(id).getLength(), 1.0F, 0.05F);
    EXPECT_GT(crowd.getPosition(id).x, place.x);

    options.radius = -1.0F;
    EXPECT_THROW(crowd.setAgent(id, options), std::invalid_argument);
    EXPECT_FLOAT_EQ(crowd.getAgentOptions(id).maxSpeed, 1.0F);
}

TEST_F(Crowd3DTest, StopsAnAgentWhoseTargetGoesAway) {
    NavMesh3D mesh = plaza(true);
    Crowd3D crowd(mesh);
    const Crowd3D::AgentId id = crowd.addAgent({.position = {-20.0F, 0.0F, 50.0F}, .radius = 0.4F, .maxSpeed = 4.0F});
    ASSERT_TRUE(crowd.setTarget(id, {20.0F, 0.0F, 50.0F}));
    for (int step = 0; step < 30; ++step) {
        crowd.step(kStep);
    }
    EXPECT_GT(crowd.getVelocity(id).getLength(), 3.0F);

    // The obstacle takes the ground around the target away, farther than a new place for it lies.
    static_cast<void>(mesh.addObstacle(NavObstacle3D::box({20.0F, 1.0F, 50.0F}, {6.0F, 1.0F, 6.0F})));
    for (int step = 0; step < 40; ++step) {
        mesh.update(nullptr);
        crowd.step(kStep);
    }
    EXPECT_FALSE(crowd.getTarget(id).has_value());
    EXPECT_EQ(crowd.getVelocity(id), math::Vec3{});
}

// An agent that changes its filter again and again uses one place of the crowd, and only different filters that agents walk by at once fill it.
TEST_F(Crowd3DTest, GivesThePlaceOfAFilterThatNoAgentWalksByToANewOne) {
    const NavMesh3D mesh = plaza();
    Crowd3D crowd(mesh);
    // clang-format off
    const auto costing = [](int cost) {
        NavQueryFilter3D filter;
        filter.setCost(1, static_cast<float>(cost));
        return filter;
    };
    // clang-format on

    Crowd3D::AgentOptions options{.position = {-20.0F, 0.0F, 30.0F}};
    const Crowd3D::AgentId id = crowd.addAgent(options);
    for (int cost = 2; cost < 50; ++cost) {
        options.filter = crowd.shareFilter(costing(cost));
        crowd.setAgent(id, options);
        EXPECT_EQ(crowd.getFilters()[crowd.getAgentOptions(id).filter], costing(cost));
    }

    for (int cost = 100; cost < 114; ++cost) {
        options.filter = crowd.shareFilter(costing(cost));
        static_cast<void>(crowd.addAgent(options));
    }
    EXPECT_THROW(static_cast<void>(crowd.shareFilter(costing(200))), std::invalid_argument);
}

} // namespace haylen::navigation3d
