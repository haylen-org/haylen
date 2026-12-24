#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeEvent.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::nodes {

class PrefabTest : public ::testing::Test {
  protected:
    PrefabTest() : fixture(getFiles()), world(getNodes().createWorld()), tree(world->getTree<nodes2d::NodeTree2D>()) {}

    // A gun stands on a turret, a turret on a tank and two tanks in a squad, each in a file of its own.
    [[nodiscard]] static std::map<std::string, std::string> getFiles() {
        // clang-format off
        return {
            {"content/gun.prefab", R"({"dimension": 2, "name": "gun", "x": 4, "children": [{"name": "muzzle", "x": 9}, {"x": 1}, {"x": 2}]})"},
            {"content/turret.prefab", R"({"dimension": 2, "name": "turret", "tags": ["weapon"], "components": {"text2d": {"text": "T1", "size": 18}}, "children": [{"prefab": "gun.prefab", "y": 3}]})"},
            {"content/tank.prefab", R"({"dimension": 2, "name": "tank", "data": {"armor": 3}, "children": [{"name": "hull"}, {"prefab": "id:turret", "nodes": {"gun/muzzle": {"x": 12}}}]})"},
            {"content/squad.prefab", R"({"dimension": 2, "name": "squad", "children": [
                {"prefab": "tank.prefab", "name": "leader", "nodes": {
                    "hull": false,
                    "turret": {"components": {"text2d": {"text": "L"}}, "children": [{"name": "flag"}]},
                    "turret/gun/#2": {"x": 7}
                }},
                {"prefab": "tank.prefab", "name": "second", "x": 50}
            ]})"},
            {"haylen-asset-ids.json", R"({"ids": {"turret": "turret.prefab"}})"},
        };
        // clang-format on
    }

    [[nodiscard]] NodesPlugin& getNodes() {
        return fixture.engine().getService<NodesPlugin>();
    }

    nodes2d::Node2D instantiate(std::string_view path, const char* overrides = "{}") {
        const auto prefab = fixture.engine().getAssets().load<std::shared_ptr<Prefab>>("prefab", path);
        return nodes2d::Node2D::from(world->instantiate(*prefab, core::Json::parse(overrides)));
    }

    nodes2d::Node2D load(const core::Json& description, const MissingNode::Listener& onMissing = {}) {
        return nodes2d::Node2D::from(NodeSerializer::load(*tree, {}, description, getNodes().getComponentTypes(), getNodes().getPrefabKinds(), onMissing));
    }

    // Starts a build of the squad over frames, whose outcome the test reads once it ended.
    std::shared_ptr<const std::optional<core::Result<Node>>> startSquad(NodesPlugin::InstanceOptions options) {
        const auto outcome = std::make_shared<std::optional<core::Result<Node>>>();
        const auto squad = fixture.engine().getAssets().load<std::shared_ptr<Prefab>>("prefab", "squad.prefab");
        getNodes().instantiateAsync(squad, tree, std::move(options), [outcome](core::Result<Node> root) { *outcome = std::move(root); });
        return outcome;
    }

    void setFile(std::string_view path, std::string_view text) {
        fixture.package().setFile("content/" + std::string(path), {text.begin(), text.end()});
    }

    [[nodiscard]] core::Json getText(const Node& node) {
        return node.getTree().getComponents().save(node)["text2d"];
    }

    test::EngineFixture fixture;
    std::shared_ptr<World> world;
    std::shared_ptr<nodes2d::NodeTree2D> tree;
};

TEST_F(PrefabTest, BuildsThePrefabsThatADescriptionNamesWithItsChanges) {
    const nodes2d::Node2D squad = instantiate("squad.prefab", R"({"x": 100, "nodes": {"second/turret/gun": {"rotation": 0.5}}, "children": [{"prefab": "gun.prefab", "name": "spare"}]})");
    EXPECT_EQ(squad.getPosition().x, 100.0F);
    EXPECT_EQ(squad.getChildCount(), 3U);
    EXPECT_FALSE(squad.find("leader/hull").isValid());
    EXPECT_TRUE(squad.find("leader/turret/flag").isValid());
    EXPECT_EQ(squad.find("leader").getData()["armor"], 3);
    EXPECT_TRUE(squad.find("leader/turret").hasTag("weapon"));

    // The options of a component merge one by one, so the leader changes its text and keeps the size of the file of the turret.
    EXPECT_EQ(getText(squad.find("leader/turret"))["text"], "L");
    EXPECT_EQ(getText(squad.find("leader/turret"))["size"], 18);
    EXPECT_EQ(getText(squad.find("second/turret"))["text"], "T1");

    // Every file changes what the files that it names hold, and leaves their other keys.
    const nodes2d::Node2D gun = nodes2d::Node2D::from(squad.find("leader/turret/gun"));
    EXPECT_EQ(gun.getPosition(), (math::Vec2{4.0F, 3.0F}));
    EXPECT_EQ(nodes2d::Node2D::from(gun.find("muzzle")).getPosition().x, 12.0F);
    EXPECT_EQ(nodes2d::Node2D::from(gun.getChildren()[1]).getPosition().x, 7.0F);
    EXPECT_EQ(nodes2d::Node2D::from(gun.getChildren()[2]).getPosition().x, 2.0F);
    EXPECT_EQ(nodes2d::Node2D::from(squad.find("second/turret/gun")).getRotation(), 0.5F);
    EXPECT_EQ(squad.find("spare").getPrefab(), "gun.prefab");
    EXPECT_EQ(squad.find("second/turret").getPrefab(), "turret.prefab");
    EXPECT_EQ(squad.find("leader/turret/gun/muzzle").getPrefab(), "");
}

TEST_F(PrefabTest, SavesAnInstanceAsItsPrefabWithWhatChanged) {
    nodes2d::Node2D leader = instantiate("tank.prefab");
    EXPECT_EQ(NodeSerializer::save(leader), core::Json::parse(R"({"dimension": 2, "prefab": "tank.prefab"})"));

    leader.setPosition({5.0F, 0.0F});
    leader.find("hull").destroy();
    leader.find("turret").setEnabled(false);
    leader.find("turret").removeTag("weapon");
    leader.find("turret/gun").getChildren()[2].destroy();
    const Node muzzle = leader.find("turret/gun/muzzle");
    nodes2d::Node2D::from(muzzle).setPosition({0.0F, 0.0F});
    static_cast<void>(muzzle.clone());
    static_cast<void>(tree->clone(instantiate("gun.prefab"), leader));
    tree->getComponents().set(leader.find("turret"), *getNodes().getComponentTypes().find("text2d"), "text", core::Variant::of(std::string("L")));
    leader.find("turret").setName("dome");

    // clang-format off
    const core::Json expected = core::Json::parse(R"({"dimension": 2, "prefab": "tank.prefab", "x": 5,
        "nodes": {
            "hull": false,
            "turret": {"name": "dome", "enabled": false, "tags": [], "components": {"text2d": {"text": "L"}}},
            "turret/gun": {"children": [{"name": "muzzle"}]},
            "turret/gun/#3": false,
            "turret/gun/muzzle": {"x": 0}
        },
        "children": [{"prefab": "gun.prefab"}]
    })");
    // clang-format on
    const core::Json saved = NodeSerializer::save(leader);
    EXPECT_EQ(saved, expected) << saved.dump(2);

    // The saved instance builds the same nodes, whose save is the same text again.
    const nodes2d::Node2D copy = load(saved);
    EXPECT_EQ(NodeSerializer::save(copy).dump(), saved.dump());
    EXPECT_EQ(nodes2d::Node2D::from(copy.find("dome/gun/muzzle")).getPosition().x, 0.0F);
    EXPECT_FALSE(copy.find("dome").isEnabled());
    EXPECT_EQ(getText(copy.find("dome")), getText(leader.find("dome")));

    // A copy of an instance and a tree that goes back to a step keep the prefab too.
    EXPECT_EQ(NodeSerializer::save(leader.clone()), saved);
    NodeTree::State state;
    tree->save(state);
    leader.destroy();
    tree->restore(state);
    EXPECT_EQ(NodeSerializer::save(leader), saved);
}

TEST_F(PrefabTest, GivesTheNextInstancesTheChangeOfAFileThatAnotherOneNames) {
    const auto squad = fixture.engine().getAssets().load<std::shared_ptr<Prefab>>("prefab", "squad.prefab");
    const Node before = world->instantiate(*squad, core::Json::object());
    setFile("gun.prefab", R"({"dimension": 2, "name": "gun", "x": 6, "children": [{"name": "muzzle", "x": 9}, {"x": 1}, {"name": "sight"}]})");
    EXPECT_EQ(fixture.engine().getAssets().reload("gun.prefab").inPlace, 1U);

    const Node after = world->instantiate(*squad, core::Json::object());
    EXPECT_EQ(nodes2d::Node2D::from(after.find("second/turret/gun")).getPosition().x, 6.0F);
    EXPECT_TRUE(after.find("second/turret/gun/sight").isValid());

    // An instance that stands keeps the nodes that it was built with and knows what it changed since.
    EXPECT_EQ(nodes2d::Node2D::from(before.find("second/turret/gun")).getPosition().x, 4.0F);
    EXPECT_EQ(NodeSerializer::save(before), core::Json::parse(R"({"dimension": 2, "prefab": "squad.prefab"})"));
}

// An update of the app may take away nodes that the save of a player changes, so the save loads without them and tells of each one, while the files of the app keep the error.
TEST_F(PrefabTest, LoadsASaveWhosePrefabLostNodes) {
    // clang-format off
    const core::Json saved = core::Json::parse(R"({"dimension": 2, "name": "level", "children": [
        {"prefab": "tank.prefab", "name": "leader", "nodes": {"hull": {"x": 3}, "mast": false, "turret/gun/scope": {"x": 1}}}
    ]})");
    // clang-format on
    std::vector<MissingNode> missing;
    const auto hear = [&missing](const MissingNode& node) { missing.push_back(node); };
    const nodes2d::Node2D level = load(saved, hear);
    EXPECT_EQ(nodes2d::Node2D::from(level.find("leader/hull")).getPosition().x, 3.0F);
    ASSERT_EQ(missing.size(), 2U);
    EXPECT_EQ(missing[0].prefab, "tank.prefab");
    EXPECT_EQ(missing[0].instance, "level/leader");
    EXPECT_EQ(missing[0].path, "mast");
    EXPECT_EQ(missing[0].changes, false);
    EXPECT_EQ(missing[1].path, "turret/gun/scope");
    EXPECT_EQ(missing[1].changes, core::Json::parse(R"({"x": 1})"));

    // Every instance of the save tells of them again, and one without a listener fails.
    const Prefab prefab = Prefab::parse(saved);
    static_cast<void>(world->instantiate(prefab, core::Json::object(), hear));
    static_cast<void>(world->instantiate(prefab, core::Json::object(), hear));
    EXPECT_EQ(missing.size(), 6U);
    EXPECT_THROW(static_cast<void>(world->instantiate(prefab, core::Json::object())), std::invalid_argument);

    setFile("camp.prefab", R"({"dimension": 2, "name": "camp", "children": [{"prefab": "tank.prefab", "nodes": {"mast": {"x": 1}}}]})");
    EXPECT_THROW(static_cast<void>(load(core::Json::parse(R"({"dimension": 2, "prefab": "camp.prefab"})"), hear)), assets::LoadError);
    EXPECT_EQ(missing.size(), 6U);
}

TEST_F(PrefabTest, BuildsOverFramesUnderARootThatStaysOffUntilItStandsWhole) {
    const core::Json expected = NodeSerializer::save(instantiate("squad.prefab", R"({"x": 100})"));
    tree->clear();
    getNodes().setBuildBudget(0.0);
    const Node level = tree->add({.name = "level"});
    std::vector<std::size_t> joined;
    static_cast<void>(level.on(NodeEvent::ChildAdded, [&joined](const Node& squad) { joined.push_back(squad.getChildCount()); }));
    const auto outcome = startSquad({.parent = level, .overrides = core::Json::parse(R"({"x": 100, "nodes": {"mast": false}})"), .onMissing = [](const MissingNode& missing) { EXPECT_EQ(missing.path, "mast"); }});

    // Without a budget each frame takes one step, so the nodes join over many frames.
    std::size_t partial = 0;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([&] {
        const std::vector<Node> squads = level.getChildren();
        if (!outcome->has_value() && !squads.empty()) {
            ++partial;
            EXPECT_FALSE(squads[0].isEnabled());
            EXPECT_TRUE(joined.empty());
        }

        return outcome->has_value();
    }));
    // clang-format on
    EXPECT_GE(partial, 5U);
    ASSERT_TRUE((*outcome)->isOk()) << (*outcome)->getFailure().message;
    EXPECT_TRUE((*outcome)->getValue().isEnabled());

    // The parent hears of the squad once every node of it stands.
    EXPECT_EQ(joined, std::vector<std::size_t>{2U});
    EXPECT_EQ(NodeSerializer::save((*outcome)->getValue()), expected);
}

TEST_F(PrefabTest, LeavesNoNodeOfABuildThatEndsEarly) {
    getNodes().setBuildBudget(0.0);
    const auto hasNodes = [this] { return tree->size() > 1; };
    {
        // The owner of the call ends, so nobody hears of the build.
        core::LifetimeSource owner;
        const auto outcome = startSquad({.owner = owner.getLifetime()});
        ASSERT_TRUE(fixture.frameUntil(hasNodes));
        owner.end();
        fixture.frames(2);
        EXPECT_EQ(tree->size(), 0U);
        EXPECT_FALSE(outcome->has_value());
    }

    // The app takes the parent away, so the build ends as one that was cancelled.
    Node parent = tree->add({.name = "level"});
    const auto lost = startSquad({.parent = parent});
    ASSERT_TRUE(fixture.frameUntil(hasNodes));
    parent.destroy();
    ASSERT_TRUE(fixture.frameUntil([&lost] { return lost->has_value(); }));
    EXPECT_EQ(tree->size(), 0U);
    ASSERT_FALSE((*lost)->isOk());
    EXPECT_EQ((*lost)->getFailure().code, core::Failure::kCancelled);

    // An asset that a component needs is missing, which the build tells before any node joins the tree.
    const auto failed = startSquad({.overrides = core::Json::parse(R"({"components": {"sprite2d": {"texture": "lost.png"}}})")});
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this, &failed] {
        EXPECT_EQ(tree->size(), 0U);
        return failed->has_value();
    }));
    // clang-format on
    ASSERT_FALSE((*failed)->isOk());
    EXPECT_NE((*failed)->getFailure().message.find("lost.png"), std::string::npos) << (*failed)->getFailure().message;
}

TEST_F(PrefabTest, SaysWhatIsWrongWithTheUseOfAPrefab) {
    setFile("self.prefab", R"({"dimension": 2, "name": "self", "children": [{"prefab": "self.prefab"}]})");
    setFile("space.prefab", R"({"dimension": 3, "name": "space"})");
    setFile("deep.prefab", R"({"dimension": 2, "name": "deep", "children": [{"prefab": "gun.prefab", "nodes": {"barrel": {"x": 1}}}]})");

    // A row holds 512 nodes, so a field of 513 rows would build more nodes than a description may.
    const core::Json row{{"dimension", 2}, {"children", core::Json(511, core::Json::object())}};
    const core::Json field{{"dimension", 2}, {"children", core::Json(513, core::Json{{"prefab", "row.prefab"}})}};
    setFile("row.prefab", row.dump());
    setFile("field.prefab", field.dump());

    const std::vector<std::pair<std::string, std::string>> cases{
        {R"({"prefab": "gun.prefab", "nodes": {"barrel": {"x": 1}}})", "changes the node \"barrel\" of its prefab, and the prefab has no node there."}, {R"({"prefab": "gun.prefab", "nodes": {"#4": false}})", "changes the node \"#4\" of its prefab, and the prefab has no node there."}, {R"({"prefab": "gun.prefab", "nodes": {"muzzle": {"prefab": "gun.prefab"}}})", "The key \"prefab\" of the node \"/muzzle\" is not for the changes of a node of a prefab."}, {R"({"prefab": "gun.prefab", "nodes": {"muzzle": {"speed": 1}}})", "The key \"speed\" of the node \"gun/muzzle\" is unknown to 2D nodes."}, {R"({"prefab": "gun.prefab", "prefabOptions": {"scene": "Night"}})", "The prefab \"gun.prefab\" takes no \"prefabOptions\", and the description gives it \"scene\"."}, {R"({"name": "gun", "nodes": {"muzzle": false}})", "The key \"nodes\" of the node \"gun\" is for a node that names its \"prefab\"."}, {R"({"prefab": 3})", "must be the path of a \".prefab\" file or of a model."}, {R"({"prefab": "tank.png"})", "The asset \"tank.png\" builds no nodes"}, {R"({"name": "ship", "prefab": "space.prefab"})", "The node \"ship\" lies among 2D nodes, and its prefab \"space.prefab\" holds 3D nodes."}, {R"({"prefab": "self.prefab"})", "self.prefab"}, {R"({"prefab": "deep.prefab"})", "The prefab \"deep.prefab\" cannot be used."}, {R"({"prefab": "lost.prefab"})", "lost.prefab"}, {R"({"prefab": "field.prefab"})", "builds more than 262144 nodes"},
    };
    for (const auto& [text, reason] : cases) {
        core::Json description = core::Json::parse(text);
        description["dimension"] = 2;
        try {
            static_cast<void>(load(description));
            ADD_FAILURE() << text;
        } catch (const std::exception& error) {
            EXPECT_NE(std::string(error.what()).find(reason), std::string::npos) << text << "\n" << error.what();
        }

        EXPECT_EQ(tree->size(), 0U) << text;
    }
}

// A tower far down the road stands in its place although the origin moved to it while its prefab still loaded.
TEST_F(PrefabTest, BuildsInThePlaceThatItWasAskedForAfterTheOriginMoved) {
    setFile("tower.prefab", R"({"dimension": 3, "name": "tower", "position": [1000, 0, 0], "children": [{"name": "flag", "position": [0, 8, 0]}, {"name": "sign", "position": [1004, 0, 0], "inheritPosition": false}]})");
    const std::shared_ptr<nodes3d::NodeTree3D> place = world->getTree<nodes3d::NodeTree3D>();
    std::optional<nodes3d::Node3D> tower;
    getNodes().instantiateAsync(std::make_shared<const Prefab>(Prefab::of("tower.prefab", Dimension::ThreeD)), place, {}, [&tower](const core::Result<Node>& root) { tower = nodes3d::Node3D::from(root.getValue()); });
    place->shiftOrigin({1000.0, 0.0, 0.0});
    ASSERT_TRUE(fixture.frameUntil([&tower] { return tower.has_value(); }));
    ASSERT_TRUE(tower->isValid());
    EXPECT_EQ(tower->getWorldPosition().x, 0.0F);
    EXPECT_EQ(place->find("tower/flag").getWorldPosition(), (math::Vec3{0.0F, 8.0F, 0.0F}));
    EXPECT_EQ(place->find("tower/sign").getWorldPosition().x, 4.0F);
}

} // namespace haylen::nodes
