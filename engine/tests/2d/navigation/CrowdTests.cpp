#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::navigation2d {

// Steps crowds on navigation meshes of 2D: many agents that cross a plaza around its pillars, the same steps on one thread and on many, agents that overlap and push apart, an agent that rounds the end of a wall, agents that cross links by their kind and the reads and writes of every agent at once.
class Crowd2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 0.1F;

    // A plaza of 1400 by 1400 units around the origin with five pillars down its middle.
    [[nodiscard]] static NavMesh2D plaza() {
        SourceGeometry2D source;
        source.addBox({0.0F, 0.0F}, {700.0F, 700.0F});
        for (int pillar = 0; pillar < 5; ++pillar) {
            source.addBox({0.0F, -360.0F + static_cast<float>(pillar) * 180.0F}, {15.0F, 15.0F}, 0.0F, SourceGeometry2D::kNone);
        }

        NavMeshSettings2D settings;
        settings.tileSize = 320.0F;
        return NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, settings);
    }

    // Places agents on a tight grid on the left of the plaza, each heading for its own place on a grid of 20 units on the right.
    static std::vector<Crowd2D::AgentId> fillPlaza(Crowd2D& crowd, int count) {
        std::vector<Crowd2D::AgentId> ids;
        const int columns = static_cast<int>(std::ceil(std::sqrt(static_cast<float>(count))));
        for (int index = 0; index < count; ++index) {
            const int column = index % columns;
            const int row = index / columns;
            const math::Vec2 start{-680.0F + static_cast<float>(column) * 13.0F, -200.0F + static_cast<float>(row) * 13.0F};
            const math::Vec2 target{40.0F + static_cast<float>(column) * 20.0F, -310.0F + static_cast<float>(row) * 20.0F};
            const Crowd2D::AgentId id = crowd.addAgent({.position = start, .radius = 4.0F, .maxSpeed = 35.0F});
            EXPECT_TRUE(crowd.setTarget(id, target));
            ids.push_back(id);
        }

        return ids;
    }

    [[nodiscard]] static std::size_t countArrived(const Crowd2D& crowd, const std::vector<Crowd2D::AgentId>& ids, float within) {
        std::size_t arrived = 0;
        for (const Crowd2D::AgentId id : ids) {
            const std::optional<math::Vec2> target = crowd.getTarget(id);
            if (target && math::Vec2::distance(crowd.getPosition(id), *target) < within) {
                ++arrived;
            }
        }

        return arrived;
    }
};

TEST_F(Crowd2DTest, CrossesAPlazaWithTwoHundredAgentsWithoutAllocatingAsItSteps) {
    test::EngineFixture fixture;
    const NavMesh2D mesh = plaza();
    Crowd2D crowd(mesh, {.maxAgents = 200, .maxAgentRadius = 4.0F});
    const std::vector<Crowd2D::AgentId> ids = fillPlaza(crowd, 200);
    core::JobSystem& jobs = fixture.engine().getJobs();

    for (int step = 0; step < 20; ++step) {
        crowd.step(kStep, &jobs);
    }

    // Once every agent has its path, a step on one thread allocates nothing.
    {
        const test::AllocationTracker tracker;
        crowd.step(kStep, nullptr);
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    int steps = 21;
    for (; steps < 900 && countArrived(crowd, ids, 10.0F) < ids.size(); ++steps) {
        crowd.step(kStep, &jobs);
    }

    for (const Crowd2D::AgentId id : ids) {
        EXPECT_EQ(crowd.getState(id), Crowd2D::AgentState::Walking);
        EXPECT_TRUE(crowd.getPosition(id).isFinite());
        EXPECT_FALSE(crowd.isPartial(id));
    }
    EXPECT_EQ(countArrived(crowd, ids, 10.0F), ids.size());
    EXPECT_LT(steps, 900);
}

TEST_F(Crowd2DTest, StepsTheSameOnOneThreadAsOnManyAndReadsEveryAgentAtOnce) {
    test::EngineFixture fixture;
    const NavMesh2D mesh = plaza();
    Crowd2D serial(mesh, {.maxAgents = 200});
    Crowd2D parallel(mesh, {.maxAgents = 200});
    fillPlaza(serial, 200);
    fillPlaza(parallel, 200);

    for (int step = 0; step < 60; ++step) {
        serial.step(kStep, nullptr);
        parallel.step(kStep, &fixture.engine().getJobs());
    }

    std::vector<float> serialPositions(serial.getAgentCount() * 2);
    std::vector<float> parallelPositions(parallel.getAgentCount() * 2);
    serial.readPositions(serialPositions);
    parallel.readPositions(parallelPositions);
    EXPECT_EQ(serialPositions, parallelPositions);

    const math::Vec2 first = serial.getPosition(serial.getAgents()[0]);
    EXPECT_EQ(serialPositions[0], first.x);
    EXPECT_EQ(serialPositions[1], first.y);

    // Targets for every agent at once take two numbers for each agent in the order of the agents.
    std::vector<float> targets(serial.getAgentCount() * 2, -600.0F);
    serial.setTargets(targets);
    const std::optional<math::Vec2> target = serial.getTarget(serial.getAgents()[0]);
    ASSERT_TRUE(target.has_value());
    EXPECT_NEAR(target->x, -600.0F, 1e-3F);
    EXPECT_THROW(serial.readVelocities(std::span(targets).first(3)), std::invalid_argument);
}

// Agents placed over each other without avoidance part until they only touch, since every pair moves its overlap apart in each step.
TEST_F(Crowd2DTest, PushesOverlappingAgentsApartWithoutAvoidance) {
    const NavMesh2D mesh = plaza();
    Crowd2D crowd(mesh, {.maxAgents = 8, .maxAgentRadius = 8.0F});
    std::vector<Crowd2D::AgentId> ids;
    for (int index = 0; index < 7; ++index) {
        const math::Vec2 offset = math::Vec2::fromAngle(static_cast<float>(index) * 0.9F, 1.0F + static_cast<float>(index) * 0.5F);
        ids.push_back(crowd.addAgent({.position = math::Vec2{-400.0F, 0.0F} + offset, .radius = 8.0F, .avoidance = Crowd2D::Avoidance::None}));
    }

    for (int step = 0; step < 60; ++step) {
        crowd.step(kStep, nullptr);
    }

    for (std::size_t first = 0; first < ids.size(); ++first) {
        EXPECT_EQ(crowd.getState(ids[first]), Crowd2D::AgentState::Walking);
        for (std::size_t second = first + 1; second < ids.size(); ++second) {
            EXPECT_GT(math::Vec2::distance(crowd.getPosition(ids[first]), crowd.getPosition(ids[second])), 15.0F);
        }
    }
}

// The mesh reaches up to the walls, so an agent that sees the next corner of its path past the end of a wall still walks around that end with its radius.
TEST_F(Crowd2DTest, KeepsItsRadiusFromTheWallsAsItShortensItsPath) {
    SourceGeometry2D source;
    source.addBox({0.0F, 0.0F}, {400.0F, 300.0F});
    source.addBox({0.0F, -150.0F}, {10.0F, 200.0F}, 0.0F, SourceGeometry2D::kNone);
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, {});
    Crowd2D crowd(mesh, {.maxAgents = 1, .maxAgentRadius = 16.0F});
    const Crowd2D::AgentId id = crowd.addAgent({.position = {-200.0F, 0.0F}, .radius = 16.0F, .maxSpeed = 60.0F, .anticipateTurns = false});
    const math::Vec2 target{200.0F, 0.0F};
    ASSERT_TRUE(crowd.setTarget(id, target));

    float closest = 16.0F;
    for (int step = 0; step < 300 && math::Vec2::distance(crowd.getPosition(id), target) > 2.0F; ++step) {
        crowd.step(0.05F, nullptr);
        if (const std::optional<NavMesh2D::WallHit> wall = mesh.findDistanceToWall(crowd.getPosition(id), closest)) {
            closest = wall->distance;
        }
    }

    // It turns once it comes within half of its radius of a corner, which cuts the turn a little.
    EXPECT_LT(math::Vec2::distance(crowd.getPosition(id), target), 2.0F);
    EXPECT_GT(closest, 12.0F);
}

TEST_F(Crowd2DTest, CrossesLinksByTheirKindAndReportsEachEntry) {
    SourceGeometry2D source;
    source.addBox({-110.0F, 0.0F}, {100.0F, 200.0F});
    source.addBox({110.0F, 0.0F}, {100.0F, 200.0F});
    source.addLink({.start = {-15.0F, -100.0F}, .end = {15.0F, -100.0F}, .kind = NavLink2D::Kind::Teleport});
    source.addLink({.start = {-15.0F, 0.0F}, .end = {15.0F, 0.0F}, .kind = NavLink2D::Kind::Ladder});
    source.addLink({.start = {-15.0F, 100.0F}, .end = {15.0F, 100.0F}, .kind = NavLink2D::Kind::Jump});
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, NavMeshSettings2D{});
    Crowd2D crowd(mesh);

    const Crowd2D::AgentId teleporting = crowd.addAgent({.position = {-60.0F, -100.0F}, .radius = 4.0F});
    const Crowd2D::AgentId climbing = crowd.addAgent({.position = {-60.0F, 0.0F}, .radius = 4.0F, .climbSpeed = 7.5F});
    const Crowd2D::AgentId waiting = crowd.addAgent({.position = {-60.0F, 100.0F}, .radius = 4.0F, .linkTraversal = Crowd2D::LinkTraversal::Manual});
    crowd.setTarget(teleporting, {60.0F, -100.0F});
    crowd.setTarget(climbing, {60.0F, 0.0F});
    crowd.setTarget(waiting, {60.0F, 100.0F});

    std::vector<Crowd2D::LinkEntry> entries;
    int climbSteps = 0;
    for (int step = 0; step < 100; ++step) {
        crowd.step(kStep);
        entries.insert(entries.end(), crowd.getLinkEntries().begin(), crowd.getLinkEntries().end());
        climbSteps += crowd.getState(climbing) == Crowd2D::AgentState::OnLink ? 1 : 0;
    }

    ASSERT_EQ(entries.size(), 3U);
    EXPECT_EQ(entries[0].kind, NavLink2D::Kind::Teleport);
    EXPECT_EQ(entries[0].agent, teleporting);
    EXPECT_GT(crowd.getPosition(teleporting).x, 50.0F);

    // A ladder of 30 units at 7.5 units a second takes four seconds besides the walk to its start.
    EXPECT_GE(climbSteps, 40);
    EXPECT_GT(crowd.getPosition(climbing).x, 50.0F);

    // A manual crossing waits at the start of the link until the app lets it go.
    EXPECT_EQ(crowd.getState(waiting), Crowd2D::AgentState::OnLink);
    EXPECT_LT(crowd.getPosition(waiting).x, 0.0F);
    EXPECT_TRUE(crowd.completeLink(waiting));
    for (int step = 0; step < 60; ++step) {
        crowd.step(kStep);
    }
    EXPECT_GT(crowd.getPosition(waiting).x, 50.0F);
}

// The middle of a wide gap lies off the mesh, so an agent that gets a new target there plans its path from the end of its link.
TEST_F(Crowd2DTest, TakesATargetWhileItCrossesALink) {
    SourceGeometry2D source;
    source.addBox({-200.0F, 0.0F}, {100.0F, 100.0F});
    source.addBox({200.0F, 0.0F}, {100.0F, 100.0F});
    source.addLink({.start = {-105.0F, 0.0F}, .end = {105.0F, 0.0F}, .kind = NavLink2D::Kind::Jump});
    const NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, NavMeshSettings2D{});
    Crowd2D crowd(mesh, {.maxAgentRadius = 4.0F});
    const Crowd2D::AgentId id = crowd.addAgent({.position = {-120.0F, 0.0F}, .radius = 4.0F});
    ASSERT_TRUE(crowd.setTarget(id, {150.0F, 0.0F}));
    for (int step = 0; step < 100 && std::fabs(crowd.getPosition(id).x) > 50.0F; ++step) {
        crowd.step(kStep);
    }
    ASSERT_EQ(crowd.getState(id), Crowd2D::AgentState::OnLink);

    // A step of a paused game moves nothing.
    const math::Vec2 paused = crowd.getPosition(id);
    crowd.step(0.0F);
    EXPECT_EQ(crowd.getPosition(id), paused);

    ASSERT_TRUE(crowd.setTarget(id, {250.0F, 60.0F}));
    for (int step = 0; step < 100; ++step) {
        crowd.step(kStep);
    }
    EXPECT_LT(math::Vec2::distance(crowd.getPosition(id), {250.0F, 60.0F}), 5.0F);
}

// An agent that never looks for a shorter way still walks around what closed the way it planned.
TEST_F(Crowd2DTest, PlansAroundAnObstacleThatClosesItsWay) {
    SourceGeometry2D source;
    source.addBox({0.0F, 0.0F}, {300.0F, 200.0F});
    NavMesh2D mesh = NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, NavMeshSettings2D{});
    Crowd2D crowd(mesh);
    const Crowd2D::AgentId id = crowd.addAgent({.position = {-250.0F, 0.0F}, .radius = 4.0F, .optimizeTopology = false});
    ASSERT_TRUE(crowd.setTarget(id, {250.0F, 0.0F}));
    crowd.step(kStep);

    static_cast<void>(mesh.addObstacle({.shape = NavObstacle2D::Shape::Box, .position = {0.0F, 0.0F}, .halfExtents = {20.0F, 100.0F}}));
    mesh.update(nullptr);
    ASSERT_TRUE(mesh.isUpToDate());
    for (int step = 0; step < 200; ++step) {
        crowd.step(kStep);
    }
    EXPECT_LT(math::Vec2::distance(crowd.getPosition(id), {250.0F, 0.0F}), 5.0F);
}

TEST_F(Crowd2DTest, KeepsIdsOfRemovedAgentsFromNamingNewOnes) {
    const NavMesh2D mesh = plaza();
    Crowd2D crowd(mesh, {.maxAgents = 2});
    const Crowd2D::AgentId first = crowd.addAgent({.position = {-100.0F, 0.0F}});
    EXPECT_TRUE(crowd.removeAgent(first));
    const Crowd2D::AgentId second = crowd.addAgent({.position = {-100.0F, 0.0F}});
    EXPECT_NE(first, second);
    EXPECT_FALSE(crowd.hasAgent(first));
    EXPECT_TRUE(crowd.hasAgent(second));

    static_cast<void>(crowd.addAgent({.position = {-120.0F, 0.0F}}));
    try {
        static_cast<void>(crowd.addAgent({.position = {-140.0F, 0.0F}}));
        FAIL() << "A full crowd took another agent.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The crowd is full with its 2 agents, the \"maxAgents\" it was made with.");
    }

    // An agent far from the mesh stays where it was put until it moves onto the mesh.
    Crowd2D lost(mesh);
    const Crowd2D::AgentId away = lost.addAgent({.position = {5000.0F, 0.0F}});
    EXPECT_EQ(lost.getState(away), Crowd2D::AgentState::Invalid);
    EXPECT_TRUE(lost.setPosition(away, {0.0F, 300.0F}));
    EXPECT_EQ(lost.getState(away), Crowd2D::AgentState::Walking);
}

// An agent whose top speed drops on its way slows down and still goes to its target, and one that takes a filter keeps its other values.
TEST_F(Crowd2DTest, ChangesTheValuesOfAnAgentOnItsWay) {
    const NavMesh2D mesh = plaza();
    Crowd2D crowd(mesh);
    const Crowd2D::AgentId id = crowd.addAgent({.position = {-200.0F, 300.0F}, .radius = 4.0F, .maxSpeed = 40.0F});
    ASSERT_TRUE(crowd.setTarget(id, {200.0F, 300.0F}));
    for (int step = 0; step < 30; ++step) {
        crowd.step(kStep);
    }
    EXPECT_GT(crowd.getVelocity(id).getLength(), 40.0F * 0.9F);

    const math::Vec2 place = crowd.getPosition(id);
    Crowd2D::AgentOptions options = crowd.getAgentOptions(id);
    options.maxSpeed = 10.0F;
    crowd.setAgent(id, options);
    EXPECT_EQ(crowd.getPosition(id), place);
    EXPECT_TRUE(crowd.getTarget(id).has_value());
    for (int step = 0; step < 30; ++step) {
        crowd.step(kStep);
    }
    EXPECT_NEAR(crowd.getVelocity(id).getLength(), 10.0F, 0.5F);
    EXPECT_GT(crowd.getPosition(id).x, place.x);

    options.radius = -1.0F;
    EXPECT_THROW(crowd.setAgent(id, options), std::invalid_argument);
    EXPECT_FLOAT_EQ(crowd.getAgentOptions(id).maxSpeed, 10.0F);
}

// An agent that changes its filter again and again uses one place of the crowd, and only different filters that agents walk by at once fill it.
TEST_F(Crowd2DTest, GivesThePlaceOfAFilterThatNoAgentWalksByToANewOne) {
    const NavMesh2D mesh = plaza();
    Crowd2D crowd(mesh);
    // clang-format off
    const auto costing = [](int cost) {
        NavQueryFilter2D filter;
        filter.setCost(1, static_cast<float>(cost));
        return filter;
    };
    // clang-format on

    Crowd2D::AgentOptions options{.position = {-200.0F, 300.0F}};
    const Crowd2D::AgentId id = crowd.addAgent(options);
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

} // namespace haylen::navigation2d
