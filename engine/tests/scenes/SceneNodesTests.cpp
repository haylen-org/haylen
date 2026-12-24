#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

#include "BuilderPlugin.h"
#include "NotesPlugin.h"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenNodes.h"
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

// A plugin written in C11 builds nodes and prefabs in the world of the scene on top, whose trees `haylen.scenes.Scenes` answers and `haylen.nodes.Trees` changes.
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

    // Raises an asset over frames until its build ended.
    void raise(std::uint64_t tree, const char* path, TestBuilderLevel& level) {
        level = {};
        ASSERT_EQ(static_cast<const TestBuilderTable*>(builder.table)->raise(builder.self, tree, path, &level, nullptr), HAYLEN_RESULT_OK);
        ASSERT_TRUE(fixture.frameUntil([&level] { return level.answers != 0; }));
    }

    // Checks the listener that the builder gave the turret.
    void checkListener(const nodes::Node& turret, std::string_view type) {
        const nodes::Component listener = turret.findComponent(fixture.engine().getService<nodes::NodesPlugin>().getComponentTypes().find(type));
        ASSERT_TRUE(listener.isValid());
        EXPECT_FALSE(listener.get("doppler").getBool());
    }

    // The level of the north holds the convoy of a note, whose second tank stands higher.
    // clang-format off
    test::EngineFixture fixture{{
        {"content/north.prefab", R"({"dimension": 2, "name": "North", "children": [{"prefab": "two.note", "nodes": {"#2": {"y": 5}}}]})"},
        {"content/two.note", "a\nb\n"},
    }, nullptr, {.appPlugins = {{.id = "c-notes", .entry = &haylen_plugin_c_notes}, {.id = "c-builder", .entry = &haylen_plugin_c_builder}}}};
    // clang-format on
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

TEST_F(SceneNodesTest, APluginOfCBuildsAPrefabWithTheNodesOfItsOwnKindOfAsset) {
    const std::shared_ptr<nodes2d::NodeTree2D> tree = scene->getWorld()->getTree<nodes2d::NodeTree2D>();
    const std::uint64_t key = tree->getKey();
    TestBuilderLevel level{};
    raise(key, "north.prefab", level);
    ASSERT_EQ(level.outcome, static_cast<std::uint32_t>(HAYLEN_NODES_BUILD_OUTCOME_COMPLETED));
    const nodes::Node convoy = tree->find("North/Convoy");
    EXPECT_EQ(tree->find("North").getKey(), level.root);
    ASSERT_EQ(convoy.getChildCount(), 2U);
    EXPECT_EQ(nodes2d::Node2D::from(convoy.getChildren()[1]).getPosition(), (math::Vec2{10.0F, 5.0F}));
    EXPECT_EQ(convoy.getPrefab(), "two.note");

    // The next level takes the nodes of the note as its file is now.
    const std::string_view longer = "a\nb\nc\n";
    fixture.package().setFile("content/two.note", {longer.begin(), longer.end()});
    fixture.engine().getAssets().reload("two.note");
    tree->clear();
    raise(key, "north.prefab", level);
    EXPECT_EQ(tree->find("North/Convoy").getChildCount(), 3U);

    // A kind that fails midway leaves none of its nodes beside the level that stands, and a build that the plugin gives up answers once.
    const std::size_t standing = tree->size();
    static_cast<const TestBuilderTable*>(builder.table)->jam(builder.self, true);
    raise(key, "two.note", level);
    EXPECT_EQ(level.outcome, static_cast<std::uint32_t>(HAYLEN_NODES_BUILD_OUTCOME_FAILED));
    EXPECT_EQ(tree->size(), standing);

    level = {};
    ASSERT_EQ(static_cast<const TestBuilderTable*>(builder.table)->raise(builder.self, key, "north.prefab", &level, nullptr), HAYLEN_RESULT_OK);
    ASSERT_EQ(static_cast<const TestBuilderTable*>(builder.table)->giveUp(builder.self, &level, nullptr), HAYLEN_RESULT_OK);
    fixture.frames(2);
    EXPECT_EQ(level.answers, 1U);
    EXPECT_EQ(level.outcome, static_cast<std::uint32_t>(HAYLEN_NODES_BUILD_OUTCOME_CANCELLED));
}

} // namespace haylen::scenes
