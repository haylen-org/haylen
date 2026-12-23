#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends3D.hpp"

namespace haylen::navigation3d {

// Walks the nodes of `agent3d` components over the mesh of their world, two floors of 40 by 20 meters with a gap between them that nothing crosses.
class AgentComponent3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        world = app.engine().getService<nodes::NodesPlugin>().createWorld();
        tree = world->getTree<nodes3d::NodeTree3D>();
        mesh = bake();
        crowd = navigation().setMesh(*world, mesh);
    }

    [[nodiscard]] static std::shared_ptr<NavMesh3D> bake() {
        SourceGeometry3D source;
        for (const float z : {0.0F, 30.0F}) {
            source.addBox({.center = {0.0F, -0.5F, z}, .rotation = math::Quat::identity(), .halfExtents = {20.0F, 0.5F, 10.0F}});
        }

        return std::make_shared<NavMesh3D>(NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, {}));
    }

    [[nodiscard]] Navigation3DPlugin& navigation() {
        return app.engine().getService<Navigation3DPlugin>();
    }

    [[nodiscard]] Agent3D addAgent(math::Vec3 position, const core::Json& options = core::Json::object()) {
        return Agent3D(tree->add({.position = position}).addComponent(navigation().getAgentType(), options));
    }

    [[nodiscard]] static nodes3d::Node3D getNode(const Agent3D& agent) {
        return nodes3d::Node3D::from(agent.getComponent().getNode());
    }

    void run(double seconds) {
        app.frames(static_cast<int>(seconds / kStep), kStep);
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
    std::shared_ptr<NavMesh3D> mesh;
    std::shared_ptr<Crowd3D> crowd;
};

// An agent takes its node to the target, turned toward its way, and tells that it arrived once.
TEST_F(AgentComponent3DTest, WalksItsNodeToItsTarget) {
    const Agent3D agent = addAgent({-10.0F, 0.0F, 0.0F}, {{"maxSpeed", 5.0F}});
    std::vector<Agent3D::Arrival> arrivals;
    const core::Connection connection = agent.onArrive([&arrivals](const Agent3D::Arrival& arrival) { arrivals.push_back(arrival); });
    ASSERT_TRUE(agent.walkTo({10.0F, 0.0F, 0.0F}));

    run(2.0);
    const math::Vec3 forward = getNode(agent).getWorldRotation().rotate(math::Vec3::forward());
    EXPECT_GT(getNode(agent).getWorldPosition().x, -8.0F);
    EXPECT_GT(forward.x, 0.99F);
    EXPECT_TRUE(arrivals.empty());

    run(5.0);
    ASSERT_EQ(arrivals.size(), 1U);
    EXPECT_FALSE(arrivals[0].partial);
    EXPECT_NEAR(getNode(agent).getWorldPosition().x, 10.0F, 0.2F);
    EXPECT_FALSE(agent.getTarget().has_value());
}

// The other floor is out of reach, so the walk ends at the edge that lies closest to the target instead of never.
TEST_F(AgentComponent3DTest, EndsAWalkThatNoWayFinishes) {
    const Agent3D agent = addAgent({0.0F, 0.0F, 0.0F}, {{"maxSpeed", 5.0F}});
    std::optional<Agent3D::Arrival> arrived;
    const core::Connection connection = agent.onArrive([&arrived](const Agent3D::Arrival& arrival) { arrived = arrival; });
    ASSERT_TRUE(agent.walkTo({0.0F, 0.0F, 30.0F}));

    run(5.0);
    ASSERT_TRUE(arrived.has_value());
    EXPECT_TRUE(arrived->partial);
    EXPECT_NEAR(arrived->position.z, 9.4F, 0.6F);
    EXPECT_FALSE(agent.getTarget().has_value());
}

// The app moves the node of an agent, takes the node off and puts it back, and the agent goes on to its target from where its node is.
TEST_F(AgentComponent3DTest, FollowsWhatTheAppDoesWithItsNode) {
    const Agent3D agent = addAgent({-10.0F, 0.0F, 0.0F}, {{"maxSpeed", 2.0F}});
    ASSERT_TRUE(agent.walkTo({18.0F, 0.0F, 0.0F}));
    run(0.5);

    getNode(agent).setWorldPosition({0.0F, 0.0F, 5.0F});
    run(0.5);
    EXPECT_GT(getNode(agent).getWorldPosition().x, 0.0F);
    EXPECT_LT(getNode(agent).getWorldPosition().x, 2.0F);

    getNode(agent).setEnabled(false);
    run(0.1);
    EXPECT_EQ(crowd->getAgentCount(), 0U);
    EXPECT_EQ(agent.getState(), Crowd3D::AgentState::Invalid);
    const float stood = getNode(agent).getWorldPosition().x;

    getNode(agent).setEnabled(true);
    run(0.5);
    EXPECT_EQ(crowd->getAgentCount(), 1U);
    EXPECT_GT(getNode(agent).getWorldPosition().x, stood);
}

// A new value reaches an agent on its way, a clone of its node walks to the same target, and both leave the crowd with their nodes.
TEST_F(AgentComponent3DTest, TakesNewValuesAndClonesOnItsWay) {
    const Agent3D agent = addAgent({-15.0F, 0.0F, 0.0F}, {{"maxSpeed", 4.0F}});
    ASSERT_TRUE(agent.walkTo({15.0F, 0.0F, 0.0F}));
    run(1.0);
    nodes::Component component = agent.getComponent();
    component.set("maxSpeed", core::Variant::fromNumber(1.0));
    run(2.0);
    EXPECT_NEAR(agent.getVelocity().getLength(), 1.0F, 0.1F);

    nodes3d::Node3D copy = getNode(agent).clone();
    copy.setWorldPosition({-15.0F, 0.0F, 5.0F});
    run(2.0);
    EXPECT_EQ(crowd->getAgentCount(), 2U);
    EXPECT_GT(copy.getWorldPosition().x, -14.5F);

    copy.destroy();
    getNode(agent).destroy();
    EXPECT_EQ(crowd->getAgentCount(), 0U);
}

// Each agent walks the mesh of its name, waits while the world has none, and moves over once another mesh takes its place.
TEST_F(AgentComponent3DTest, JoinsTheMeshOfItsName) {
    const Agent3D large = addAgent({0.0F, 0.0F, 0.0F}, {{"mesh", "large"}, {"radius", 1.0F}});
    ASSERT_TRUE(large.walkTo({10.0F, 0.0F, 0.0F}));
    run(0.1);
    EXPECT_EQ(large.getCrowd(), nullptr);

    const std::shared_ptr<Crowd3D> wide = navigation().setMesh(*world, bake(), "large", {.maxAgentRadius = 1.0F});
    run(0.5);
    EXPECT_EQ(large.getCrowd(), wide);
    EXPECT_EQ(crowd->getAgentCount(), 0U);
    EXPECT_GT(getNode(large).getWorldPosition().x, 0.0F);

    const std::shared_ptr<Crowd3D> next = navigation().setMesh(*world, bake(), "large", {.maxAgentRadius = 1.0F});
    run(0.1);
    EXPECT_EQ(large.getCrowd(), next);
    EXPECT_EQ(wide->getAgentCount(), 0U);
}

// Listeners change the nodes that they hear of, and a paused world holds its agents where they are.
TEST_F(AgentComponent3DTest, RemovesItsNodeInItsListenerAndStopsWithItsWorld) {
    const Agent3D agent = addAgent({0.0F, 0.0F, 0.0F});
    nodes3d::Node3D node = getNode(agent);
    const core::Connection connection = agent.onArrive([&node](const Agent3D::Arrival&) { node.destroy(); });
    ASSERT_TRUE(agent.walkTo({2.0F, 0.0F, 0.0F}));
    run(0.2);

    world->setPaused(true);
    const math::Vec3 stood = node.getWorldPosition();
    run(0.5);
    EXPECT_EQ(node.getWorldPosition(), stood);

    world->setPaused(false);
    run(3.0);
    EXPECT_FALSE(node.isValid());
    EXPECT_EQ(crowd->getAgentCount(), 0U);
}

} // namespace haylen::navigation3d
