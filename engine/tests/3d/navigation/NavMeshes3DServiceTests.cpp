#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "3d/navigation/LentNavMesh3D.hpp"
#include "PatrolPlugin.h"
#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Agents3DClient.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/NavMeshes3DClient.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/test/FakeNavigation3DNavMesh3D.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends3D.hpp"

namespace haylen::navigation3d {

// Plugins of every language reach the meshes and the crowds of the worlds of 3D through `haylen.navigation3d.NavMeshes3D` and the agents of the nodes through `haylen.navigation3d.Agents3D`, such as the patrols of a plugin of C.
class NavMeshes3DServiceTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;
    static constexpr math::Vec3 kStart{-5.0F, 0.0F, 0.0F};
    static constexpr math::Vec3 kGoal{5.0F, 0.0F, 0.0F};

    // A floor of 40 by 20 meters around the origin.
    [[nodiscard]] static std::shared_ptr<NavMesh3D> bake() {
        SourceGeometry3D source;
        source.addBox({.center = {0.0F, -0.5F, 0.0F}, .rotation = math::Quat::identity(), .halfExtents = {20.0F, 0.5F, 10.0F}});
        return std::make_shared<NavMesh3D>(NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, {}));
    }

    [[nodiscard]] Navigation3DPlugin& navigation() {
        return app.engine().getService<Navigation3DPlugin>();
    }

    [[nodiscard]] HaylenResult send(std::uint64_t node, float& length) {
        return getPatrols().send3D(patrols.self, tree->getKey(), node, core::ContractValues::toC(kStart), core::ContractValues::toC(kGoal), &length, &failure);
    }

    [[nodiscard]] const TestPatrolsTable& getPatrols() const {
        return *static_cast<const TestPatrolsTable*>(patrols.table);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    // A mesh of a fake gives every function, as a mesh of the built-in backend does.
    [[nodiscard]] NavigationCapabilities3D offered() {
        return navigation().getBackends().getSelected()->getCapabilities();
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-patrols", .entry = &haylen_plugin_c_patrols}}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D guard = tree->add({.name = "Guard", .position = kStart});
    HaylenObject patrols = app.engine().findObject(core::Names::intern(TEST_PATROLS_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(NavMeshes3DServiceTest, APluginSendsAnAgentAndWalksOneOfItsOwnBesideIt) {
    const std::shared_ptr<Crowd3D> crowd = navigation().setMesh(*world, bake());
    const Agent3D agent(guard.addComponent(navigation().getAgentType(), {{"maxSpeed", 4.0F}}));
    float length = 0.0F;
    ASSERT_EQ(send(guard.getKey(), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 10.0F, 0.1F);
    app.frames(60, kStep);
    EXPECT_EQ(crowd->getAgentCount(), 2U);

    const Agents3DClient agents = app.engine().getClient<Agents3DClient>();
    const Agents3DClient::Facts facts = agents.getFacts(tree->getKey(), guard.getKey());
    EXPECT_TRUE(facts.joined);
    EXPECT_TRUE(facts.hasTarget);
    EXPECT_EQ(std::optional(facts.agent), agent.getId());
    EXPECT_FLOAT_EQ(facts.velocity.x, agent.getVelocity().x);

    app.frames(240, kStep);
    HaylenVec3 arrival{};
    ASSERT_EQ(getPatrols().getArrival(patrols.self, &arrival), 1U);
    EXPECT_NEAR(arrival.x, kGoal.x, 0.5F);
    EXPECT_NEAR(guard.getWorldPosition().x, kGoal.x, 0.5F);
    for (const Crowd3D::AgentId walker : crowd->getAgents()) {
        EXPECT_NEAR(crowd->getPosition(walker).x, kGoal.x, 0.5F);
    }
}

TEST_F(NavMeshes3DServiceTest, APluginGivesTheWorldAMeshThatItBakedAndTakesItAway) {
    static_cast<void>(guard.addComponent(navigation().getAgentType(), {{"maxSpeed", 4.0F}}));
    HaylenInstance floor{};
    ASSERT_EQ(getPatrols().raise3D(patrols.self, tree->getKey(), &floor, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(floor.type, app.engine().getTypes().get<NavMesh3D>().getId());
    EXPECT_EQ(floor.pointer, navigation().findMesh(*world).get());

    float length = 0.0F;
    ASSERT_EQ(send(guard.getKey(), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 10.0F, 0.1F);
    app.frames(300, kStep);
    EXPECT_NEAR(guard.getWorldPosition().x, kGoal.x, 0.5F);

    ASSERT_EQ(getPatrols().clear3D(patrols.self, tree->getKey(), &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(navigation().findMesh(*world), nullptr);
    app.frames(1, kStep);
    EXPECT_FALSE(app.engine().getClient<Agents3DClient>().getFacts(tree->getKey(), guard.getKey()).joined);
}

// The engine wraps the mesh as it wraps the meshes of a backend that the app chose, and lets it go with the last holder.
TEST_F(NavMeshes3DServiceTest, AMeshOfABackendOfAPluginBecomesOneOfTheEngine) {
    test::FakeNavigation3DNavMesh3D own;
    int releases = 0;
    own.answers.release = [&releases] { ++releases; };
    own.answers.findPath = [](math::Vec3, math::Vec3, const NavMesh3DClient::Query&, HaylenSink) { return NavMesh3DClient::PathFacts{.length = 7.0F}; };

    const auto meshes = app.engine().getClient<NavMeshes3DClient>();
    EXPECT_THROW(static_cast<void>(meshes.getInstance(own.getClient())), core::ContractError);
    EXPECT_THROW(static_cast<void>(meshes.fromBackend(own.getClient(), {})), core::ContractError);
    const NavMesh3DClient mesh = meshes.fromBackend(own.getClient(), offered());
    const HaylenInstance instance = meshes.getInstance(mesh);
    ASSERT_NE(instance.pointer, nullptr);
    EXPECT_FLOAT_EQ(static_cast<const NavMesh3D*>(instance.pointer)->findPath(kStart, kGoal).length, 7.0F);
    EXPECT_EQ(releases, 0);
    mesh.release();
    EXPECT_EQ(releases, 1);
}

// A plugin that lets the wait for its mesh go without an answer fails it in the next frame, so no coroutine waits for that mesh.
TEST_F(NavMeshes3DServiceTest, FailsTheWaitForAMeshWhosePluginLetsItGoWithoutAnAnswer) {
    test::FakeNavigation3DNavMesh3D own;
    own.answers.getCounts = [] { return NavMesh3DClient::Counts{.upToDate = true}; };
    own.answers.whenUpToDate = [](HaylenCallback done) { core::ContractCallback(done).release(); };
    const NavMesh3DClient mesh = app.engine().getClient<NavMeshes3DClient>().fromBackend(own.getClient(), offered());
    const std::shared_ptr<NavMesh3D> held = LentNavMesh3D::find(mesh);
    ASSERT_NE(held, nullptr);

    std::vector<std::string> failures;
    held->whenUpToDate([&failures](const core::Result<void>& result) { failures.push_back(result.isOk() ? "up to date" : result.getFailure().message); });
    EXPECT_FALSE(held->isUpToDate()) << "The mesh still owes the answer.";
    app.frames(2, kStep);
    EXPECT_EQ(failures, std::vector<std::string>{"The navigation backend of a plugin let the wait for its mesh go without an answer."});
    EXPECT_TRUE(held->isUpToDate());
    mesh.release();
}

TEST_F(NavMeshes3DServiceTest, FailsInWordsForWhatTheWorldLacks) {
    float length = 0.0F;
    EXPECT_EQ(send(guard.getKey(), length), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_NE(message.find("holds no component of the type \"agent3d\"."), std::string::npos) << message;

    static_cast<void>(guard.addComponent(navigation().getAgentType()));
    EXPECT_EQ(send(guard.getKey(), length), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_NE(message.find("has no navigation mesh named \"\"."), std::string::npos) << message;
}

} // namespace haylen::navigation3d
