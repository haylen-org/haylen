#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/2d/navigation/Agent2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::navigation2d {

// Walks the nodes of `agent2d` components over the mesh of their world, two floors of 800 by 400 units with a gap between them that nothing crosses.
class AgentComponent2DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        world = app.engine().getService<nodes::NodesPlugin>().createWorld();
        tree = world->getTree<nodes2d::NodeTree2D>();
        mesh = bake();
        crowd = navigation().setMesh(*world, mesh);
    }

    [[nodiscard]] static std::shared_ptr<NavMesh2D> bake() {
        SourceGeometry2D source;
        for (const float y : {0.0F, 600.0F}) {
            source.addBox({0.0F, y}, {400.0F, 200.0F});
        }

        return std::make_shared<NavMesh2D>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, {}));
    }

    [[nodiscard]] Navigation2DPlugin& navigation() {
        return app.engine().getService<Navigation2DPlugin>();
    }

    [[nodiscard]] Agent2D addAgent(math::Vec2 position, const core::Json& options = core::Json::object()) {
        return Agent2D(tree->add({.position = position}).addComponent(navigation().getAgentType(), options));
    }

    [[nodiscard]] static nodes2d::Node2D getNode(const Agent2D& agent) {
        return nodes2d::Node2D::from(agent.getComponent().getNode());
    }

    void run(double seconds) {
        app.frames(static_cast<int>(seconds / kStep), kStep);
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<nodes2d::NodeTree2D> tree;
    std::shared_ptr<NavMesh2D> mesh;
    std::shared_ptr<Crowd2D> crowd;
};

// An agent takes its node to the target, turned toward its way, and tells that it arrived once.
TEST_F(AgentComponent2DTest, WalksItsNodeToItsTarget) {
    const Agent2D agent = addAgent({-200.0F, -100.0F}, {{"turnSpeed", 8.0F}});
    std::vector<Agent2D::Arrival> arrivals;
    const core::Connection connection = agent.onArrive([&arrivals](const Agent2D::Arrival& arrival) { arrivals.push_back(arrival); });
    ASSERT_TRUE(agent.walkTo({0.0F, 100.0F}));

    run(1.5);
    EXPECT_GT(getNode(agent).getWorldPosition().x, -180.0F);
    EXPECT_NEAR(getNode(agent).getWorldRotation(), 0.7853982F, 0.05F);
    EXPECT_TRUE(arrivals.empty());

    run(4.0);
    ASSERT_EQ(arrivals.size(), 1U);
    EXPECT_FALSE(arrivals[0].partial);
    EXPECT_LT(math::Vec2::distance(getNode(agent).getWorldPosition(), {0.0F, 100.0F}), 4.0F);
    EXPECT_FALSE(agent.getTarget().has_value());
}

// The other floor is out of reach, so the walk ends at the edge that lies closest to the target instead of never, and the node keeps its rotation by default.
TEST_F(AgentComponent2DTest, EndsAWalkThatNoWayFinishes) {
    const Agent2D agent = addAgent({0.0F, 0.0F});
    std::optional<Agent2D::Arrival> arrived;
    const core::Connection connection = agent.onArrive([&arrived](const Agent2D::Arrival& arrival) { arrived = arrival; });
    ASSERT_TRUE(agent.walkTo({0.0F, 600.0F}));

    run(5.0);
    ASSERT_TRUE(arrived.has_value());
    EXPECT_TRUE(arrived->partial);
    EXPECT_NEAR(arrived->position.y, 184.0F, 10.0F);
    EXPECT_EQ(getNode(agent).getWorldRotation(), 0.0F);
    EXPECT_FALSE(agent.getTarget().has_value());
}

// Guards that walk to one chest from all sides stand around it, and each of them tells that it arrived, also in the ring behind the first ones and when an app sends it there in every frame.
TEST_F(AgentComponent2DTest, EndsTheWalkOfEveryAgentThatIsSentToOnePlace) {
    constexpr math::Vec2 kChest{0.0F, 0.0F};
    std::vector<Agent2D> guards;
    std::vector<core::Connection> connections;
    std::vector<int> arrivals(6, 0);
    for (const math::Vec2 start : {math::Vec2{-200.0F, 0.0F}, math::Vec2{200.0F, 0.0F}, math::Vec2{-220.0F, 60.0F}, math::Vec2{-220.0F, -60.0F}, math::Vec2{220.0F, 80.0F}, math::Vec2{0.0F, -140.0F}}) {
        const std::size_t index = guards.size();
        guards.push_back(addAgent(start, {{"maxSpeed", 200.0F}}));
        connections.push_back(guards.back().onArrive([&arrivals, index](const Agent2D::Arrival& arrival) { arrivals[index] += arrival.partial ? 100 : 1; }));
        ASSERT_TRUE(guards.back().walkTo(kChest));
    }

    for (int frame = 0; frame < static_cast<int>(12.0 / kStep); ++frame) {
        if (arrivals[1] == 0) {
            static_cast<void>(guards[1].walkTo(kChest));
        }

        app.frames(1, kStep);
    }

    EXPECT_EQ(arrivals, std::vector<int>(6, 1));
}

// An agent that arrived in the ring around its target goes on to the target when the app asks again once the others left.
TEST_F(AgentComponent2DTest, GoesOnToItsTargetOnceTheOthersLeft) {
    std::vector<Agent2D> guards;
    for (const math::Vec2 start : {math::Vec2{-200.0F, 0.0F}, math::Vec2{200.0F, 0.0F}, math::Vec2{-220.0F, 60.0F}, math::Vec2{-220.0F, -60.0F}, math::Vec2{220.0F, 80.0F}, math::Vec2{0.0F, -140.0F}}) {
        guards.push_back(addAgent(start, {{"maxSpeed", 200.0F}}));
        ASSERT_TRUE(guards.back().walkTo({}));
    }

    run(12.0);
    const auto distance = [](const Agent2D& guard) { return getNode(guard).getWorldPosition().getLength(); };
    std::ranges::sort(guards, {}, distance);
    ASSERT_GT(distance(guards.back()), 16.0F);
    for (std::size_t index = 0; index + 1 < guards.size(); ++index) {
        ASSERT_TRUE(guards[index].walkTo({300.0F, -100.0F + static_cast<float>(index) * 50.0F}));
    }

    run(4.0);
    ASSERT_FALSE(guards.back().getTarget().has_value());
    ASSERT_TRUE(guards.back().walkTo({}));
    run(3.0);
    EXPECT_FALSE(guards.back().getTarget().has_value());
    EXPECT_LT(distance(guards.back()), 2.5F);
}

// Two agents side by side whose walk to one place hardly moves, far from it, go on walking instead of telling that they arrived.
TEST_F(AgentComponent2DTest, NeverArrivesFarFromItsTargetBesideAnotherAgent) {
    const std::vector<Agent2D> walkers{addAgent({-200.0F, 0.0F}, {{"maxSpeed", 0.5F}}), addAgent({-240.0F, 0.0F}, {{"maxSpeed", 0.5F}})};
    std::vector<core::Connection> connections;
    int arrivals = 0;
    for (const Agent2D& walker : walkers) {
        connections.push_back(walker.onArrive([&arrivals](const Agent2D::Arrival&) { ++arrivals; }));
        ASSERT_TRUE(walker.walkTo({300.0F, 0.0F}));
    }

    run(3.0);
    EXPECT_EQ(arrivals, 0);
    EXPECT_TRUE(walkers.front().getTarget().has_value());
}

// An agent that a queue holds up far from its target waits there and goes on once the way is free.
TEST_F(AgentComponent2DTest, WaitsBehindAnAgentThatStandsInItsWay) {
    const Agent2D walker = addAgent({-200.0F, 0.0F}, {{"maxSpeed", 200.0F}});
    int arrivals = 0;
    const core::Connection connection = walker.onArrive([&arrivals](const Agent2D::Arrival&) { ++arrivals; });
    ASSERT_TRUE(walker.walkTo({220.0F, -100.0F}));
    run(0.5);
    const Agent2D blocker = addAgent(getNode(walker).getWorldPosition(), {{"maxSpeed", 200.0F}});
    run(1.0);
    EXPECT_EQ(arrivals, 0);
    run(10.0);
    EXPECT_EQ(arrivals, 1);
    EXPECT_NEAR(math::Vec2::distance(getNode(walker).getWorldPosition(), math::Vec2{220.0F, -100.0F}), 0.0F, 4.0F);
}

// The app moves the node of an agent, takes the node off and puts it back, and the agent goes on to its target from where its node is.
TEST_F(AgentComponent2DTest, FollowsWhatTheAppDoesWithItsNode) {
    const Agent2D agent = addAgent({-300.0F, 0.0F}, {{"maxSpeed", 60.0F}});
    ASSERT_TRUE(agent.walkTo({350.0F, 0.0F}));
    run(0.5);

    getNode(agent).setWorldPosition({0.0F, 100.0F});
    run(0.5);
    EXPECT_GT(getNode(agent).getWorldPosition().x, 0.0F);
    EXPECT_LT(getNode(agent).getWorldPosition().x, 60.0F);

    getNode(agent).setEnabled(false);
    run(0.1);
    EXPECT_EQ(crowd->getAgentCount(), 0U);
    EXPECT_EQ(agent.getState(), Crowd2D::AgentState::Invalid);
    const float stood = getNode(agent).getWorldPosition().x;

    getNode(agent).setEnabled(true);
    run(0.5);
    EXPECT_EQ(crowd->getAgentCount(), 1U);
    EXPECT_GT(getNode(agent).getWorldPosition().x, stood);
}

// A new value reaches an agent on its way, a clone of its node walks to the same target, and both leave the crowd with their nodes.
TEST_F(AgentComponent2DTest, TakesNewValuesAndClonesOnItsWay) {
    const Agent2D agent = addAgent({-350.0F, 0.0F});
    ASSERT_TRUE(agent.walkTo({350.0F, 0.0F}));
    run(1.0);
    nodes::Component component = agent.getComponent();
    component.set("maxSpeed", core::Variant::fromNumber(30.0));
    run(1.0);
    EXPECT_NEAR(agent.getVelocity().getLength(), 30.0F, 3.0F);

    nodes2d::Node2D copy = getNode(agent).clone();
    copy.setWorldPosition({-350.0F, 100.0F});
    run(2.0);
    EXPECT_EQ(crowd->getAgentCount(), 2U);
    EXPECT_GT(copy.getWorldPosition().x, -340.0F);

    copy.destroy();
    getNode(agent).destroy();
    EXPECT_EQ(crowd->getAgentCount(), 0U);
}

// The app moves the node by the velocity of its agent and holds it back on the way, and the agent stays with it at its speed until both reach the target.
TEST_F(AgentComponent2DTest, StaysWithANodeThatTheAppMoves) {
    const Agent2D agent = addAgent({-200.0F, 0.0F}, {{"movesNode", false}});
    std::optional<Agent2D::Arrival> arrived;
    const core::Connection connection = agent.onArrive([&arrived](const Agent2D::Arrival& arrival) { arrived = arrival; });
    ASSERT_TRUE(agent.walkTo({200.0F, 0.0F}));

    run(1.0);
    nodes2d::Node2D node = getNode(agent);
    EXPECT_EQ(node.getWorldPosition(), math::Vec2(-200.0F, 0.0F));

    constexpr int kHeldFrames = 60;
    constexpr int kFrames = 600;
    for (int frame = 0; frame < kFrames && !arrived; ++frame) {
        app.frames(1, kStep);
        const std::optional<Crowd2D::AgentId> id = agent.getId();
        ASSERT_TRUE(id.has_value());
        EXPECT_LT(math::Vec2::distance(crowd->getPosition(*id), node.getWorldPosition()), 1.0F);

        if (frame < kHeldFrames) {
            EXPECT_GT(agent.getVelocity().x, 100.0F);
        } else {
            node.setWorldPosition(node.getWorldPosition() + agent.getVelocity() * static_cast<float>(kStep));
        }
    }

    ASSERT_TRUE(arrived.has_value());
    EXPECT_FALSE(arrived->partial);
    EXPECT_LT(math::Vec2::distance(node.getWorldPosition(), {200.0F, 0.0F}), 4.0F);
}

// Each agent walks the mesh of its name, waits while the world has none, and moves over once another mesh takes its place.
TEST_F(AgentComponent2DTest, JoinsTheMeshOfItsName) {
    const Agent2D boat = addAgent({0.0F, 0.0F}, {{"mesh", "water"}});
    ASSERT_TRUE(boat.walkTo({200.0F, 0.0F}));
    run(0.1);
    EXPECT_EQ(boat.getCrowd(), nullptr);

    const std::shared_ptr<Crowd2D> water = navigation().setMesh(*world, bake(), "water");
    run(0.5);
    EXPECT_EQ(boat.getCrowd(), water);
    EXPECT_EQ(crowd->getAgentCount(), 0U);
    EXPECT_GT(getNode(boat).getWorldPosition().x, 0.0F);

    const std::shared_ptr<Crowd2D> next = navigation().setMesh(*world, bake(), "water");
    run(0.1);
    EXPECT_EQ(boat.getCrowd(), next);
    EXPECT_EQ(water->getAgentCount(), 0U);
}

// The agents that arrive in one step tell one after the other, and one that a listener took away before its turn tells nothing.
TEST_F(AgentComponent2DTest, TellsNoArrivalOfAnAgentThatAListenerTookAway) {
    const Agent2D agent = addAgent({-100.0F, 0.0F});
    const Agent2D other = addAgent({100.0F, 0.0F});
    int arrivals = 0;
    // clang-format off
    static_cast<void>(agent.onArrive([&arrivals, &other](const Agent2D::Arrival&) {
        ++arrivals;
        getNode(other).destroy();
    }));
    static_cast<void>(other.onArrive([&arrivals, &agent](const Agent2D::Arrival&) {
        ++arrivals;
        getNode(agent).destroy();
    }));
    // clang-format on
    ASSERT_TRUE(agent.walkTo({-100.0F, 0.0F}));
    ASSERT_TRUE(other.walkTo({100.0F, 0.0F}));
    run(0.5);
    EXPECT_EQ(arrivals, 1);
    EXPECT_EQ(crowd->getAgentCount(), 1U);
}

// Listeners change the nodes that they hear of, and a paused world holds its agents where they are.
TEST_F(AgentComponent2DTest, RemovesItsNodeInItsListenerAndStopsWithItsWorld) {
    const Agent2D agent = addAgent({0.0F, 0.0F});
    nodes2d::Node2D node = getNode(agent);
    const core::Connection connection = agent.onArrive([&node](const Agent2D::Arrival&) { node.destroy(); });
    ASSERT_TRUE(agent.walkTo({60.0F, 0.0F}));
    run(0.2);

    world->setPaused(true);
    const math::Vec2 stood = node.getWorldPosition();
    run(0.5);
    EXPECT_EQ(node.getWorldPosition(), stood);

    world->setPaused(false);
    run(3.0);
    EXPECT_FALSE(node.isValid());
    EXPECT_EQ(crowd->getAgentCount(), 0U);
}

} // namespace haylen::navigation2d
