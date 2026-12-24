#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string_view>

#include "BuilderPlugin.h"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::scenes {

// A plugin written in C11 builds nodes in the world of the scene on top, whose trees `haylen.scenes.Scenes` answers and `haylen.nodes.Trees` changes.
class SceneNodesTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.engine().getService<core::SceneManager>().push(scene);
        fixture.frames(2);
        ASSERT_EQ(scene->getState(), core::Scene::State::Active);
        builder = fixture.engine().findObject(core::Names::intern(TEST_BUILDER_SERVICE));
        ASSERT_NE(builder.table, nullptr);
    }

    [[nodiscard]] TestBuilderTank build(std::uint32_t dimension) const {
        TestBuilderTank tank{.dimension = dimension, .tree = 0, .hull = 0, .turret = 0};
        EXPECT_EQ(static_cast<const TestBuilderTable*>(builder.table)->build(builder.self, &tank, nullptr), HAYLEN_RESULT_OK);
        return tank;
    }

    [[nodiscard]] HaylenResult takeApart(const TestBuilderTank& tank) const {
        return static_cast<const TestBuilderTable*>(builder.table)->takeApart(builder.self, &tank, nullptr);
    }

    // Checks the listener that the builder gave the turret.
    void checkListener(const nodes::Node& turret, std::string_view type) {
        const nodes::Component listener = turret.findComponent(fixture.engine().getService<nodes::NodesPlugin>().getComponentTypes().find(type));
        ASSERT_TRUE(listener.isValid());
        EXPECT_FALSE(listener.get("doppler").getBool());
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-builder", .entry = &haylen_plugin_c_builder}}}};
    std::shared_ptr<core::Scene> scene = std::make_shared<core::Scene>();
    HaylenObject builder{};
};

TEST_F(SceneNodesTest, APluginOfCBuildsMovesAndDestroysNodesOf2D) {
    const TestBuilderTank tank = build(2);
    const std::shared_ptr<nodes2d::NodeTree2D> tree = scene->getWorld()->getTree<nodes2d::NodeTree2D>();
    ASSERT_EQ(tank.tree, tree->getKey());
    EXPECT_EQ(nodes2d::Node2D::from(tree->find("Hull")).getPosition(), (math::Vec2{3.0F, 0.0F}));
    const nodes::Node turret = tree->find("Hull/Turret");
    ASSERT_EQ(turret.getKey(), tank.turret);
    checkListener(turret, "listener2d");

    ASSERT_EQ(takeApart(tank), HAYLEN_RESULT_OK);
    EXPECT_EQ(tree->size(), 1U);
    EXPECT_TRUE(turret.getComponents().empty());
    EXPECT_EQ(nodes2d::Node2D::from(turret).getPosition(), (math::Vec2{3.0F, 0.0F}));
}

TEST_F(SceneNodesTest, APluginOfCBuildsMovesAndDestroysNodesOf3D) {
    const TestBuilderTank tank = build(3);
    const std::shared_ptr<nodes3d::NodeTree3D> tree = scene->getWorld()->getTree<nodes3d::NodeTree3D>();
    ASSERT_EQ(tank.tree, tree->getKey());
    EXPECT_EQ(nodes3d::Node3D::from(tree->find("Hull")).getPosition(), (math::Vec3{3.0F, 0.0F, 0.0F}));
    const nodes::Node turret = tree->find("Hull/Turret");
    ASSERT_EQ(turret.getKey(), tank.turret);
    checkListener(turret, "listener3d");

    ASSERT_EQ(takeApart(tank), HAYLEN_RESULT_OK);
    EXPECT_EQ(tree->size(), 1U);
    EXPECT_TRUE(turret.getComponents().empty());
    EXPECT_EQ(nodes3d::Node3D::from(turret).getPosition(), (math::Vec3{3.0F, 0.0F, 0.0F}));

    // The key of a node that is gone never reaches the node that took its place.
    const auto trees = fixture.engine().getClient<nodes::TreesClient>();
    static_cast<void>(trees.add(tank.tree, 0, "Next"));
    try {
        static_cast<void>(trees.getNode(tank.tree, tank.hull));
        FAIL() << "The key of the destroyed node still answers.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_STALE);
    }
}

} // namespace haylen::scenes
