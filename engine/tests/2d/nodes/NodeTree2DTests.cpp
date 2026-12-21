#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeSerializer.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/nodes/Prefab.hpp"
#include "haylen/2d/physics/World.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/TestFiles.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::nodes2d {

class NodeTreeTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string png(int width, int height) {
        const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(width, height, 0xFFFFFFFFU);
        return {bytes.begin(), bytes.end()};
    }
};

using NodeSerializerTest = NodeTreeTest;

TEST_F(NodeTreeTest, ComposesNestedTransformsLikeTheirProduct) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D tank = tree->add({.name = "tank", .position = {100.0F, 50.0F}, .rotation = 0.5F, .scale = {2.0F, 1.5F}});
    Node2D turret = tank.add({.name = "turret", .position = {10.0F, -4.0F}, .rotation = -0.25F, .scale = {0.5F, 0.5F}});
    const Node2D barrel = turret.add({.name = "barrel", .position = {8.0F, 0.0F}, .rotation = 0.1F});
    tree->update(0.0F);

    const haylen::math::Transform2D expected = haylen::math::Transform2D::compose({100.0F, 50.0F}, 0.5F, {2.0F, 1.5F}) * haylen::math::Transform2D::compose({10.0F, -4.0F}, -0.25F, {0.5F, 0.5F}) * haylen::math::Transform2D::compose({8.0F, 0.0F}, 0.1F, {1.0F, 1.0F});
    test::VectorExpectations::expectNear(barrel.toWorld({3.0F, 2.0F}), expected.apply({3.0F, 2.0F}));
    test::VectorExpectations::expectNear(barrel.toLocal(expected.apply({3.0F, 2.0F})), {3.0F, 2.0F});
    EXPECT_EQ(barrel.getPath(), "tank/turret/barrel");
    EXPECT_EQ(tree->find("tank/turret/barrel"), barrel);
    EXPECT_EQ(tank.find("turret"), turret);
    EXPECT_FALSE(tree->find("tank/missing").isValid());

    // Moving the root moves every descendant at the next update, and the local state of the children stays.
    tank.setPosition({0.0F, 0.0F});
    tank.setRotation(0.0F);
    tank.setScale({1.0F, 1.0F});
    tree->update(0.0F);
    const haylen::math::Transform2D moved = haylen::math::Transform2D::compose({10.0F, -4.0F}, -0.25F, {0.5F, 0.5F}) * haylen::math::Transform2D::compose({8.0F, 0.0F}, 0.1F, {1.0F, 1.0F});
    test::VectorExpectations::expectNear(barrel.toWorld({}), moved.apply({}));
    test::VectorExpectations::expectNear(turret.getPosition(), {10.0F, -4.0F});

    // A node moved under another parent keeps its local transform.
    const Node2D other = tree->add({.name = "other", .position = {500.0F, 0.0F}});
    turret.setParent(other);
    tree->update(0.0F);
    test::VectorExpectations::expectNear(turret.toWorld({}), {510.0F, -4.0F});
    EXPECT_EQ(turret.getPath(), "other/turret");
    EXPECT_EQ(tank.getChildCount(), 0U);
    EXPECT_THROW(other.getTree().find("other").setParent(barrel), std::invalid_argument);
}

TEST_F(NodeTreeTest, InheritsColorsVisibilityAndLayers) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D root = tree->add({.color = {1.0F, 0.5F, 1.0F, 0.5F}, .layer = 2});
    const Node2D child = root.add({.color = {0.5F, 1.0F, 1.0F, 1.0F}, .layer = 3});
    tree->update(0.0F);
    EXPECT_EQ(child.getWorldColor(), (haylen::math::Color{0.5F, 0.5F, 1.0F, 0.5F}));
    EXPECT_EQ(child.getWorldLayer(), 5);
    EXPECT_TRUE(child.isWorldVisible());

    root.setVisible(false);
    tree->update(0.0F);
    EXPECT_FALSE(child.isWorldVisible());
    EXPECT_TRUE(child.isVisible());
}

TEST_F(NodeTreeTest, InvalidatesHandlesOfDestroyedNodesAndOfGoneTrees) {
    std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D parent = tree->add({.name = "parent"});
    const Node2D child = parent.add({.name = "child"});
    const Node2D grandchild = child.add({.name = "grandchild"});

    std::vector<std::string> gone;
    tree->destroyed.connect([&gone](const Node2D& node) { gone.push_back(node.getName()); });
    bool watched = false;
    (void)tree->onDestroyed(child, [&watched, &child](const Node2D& node) { watched = node == child; });
    parent.destroy();

    EXPECT_EQ(gone, (std::vector<std::string>{"grandchild", "child", "parent"}));
    EXPECT_TRUE(watched);
    EXPECT_FALSE(child.isValid());
    EXPECT_FALSE(grandchild.isValid());
    EXPECT_EQ(tree->size(), 0U);
    EXPECT_THROW((void)child.getName(), std::logic_error);

    // A new node takes the slot of a destroyed one with a new generation, so old handles stay invalid.
    const Node2D reused = tree->add({.name = "reused"});
    EXPECT_TRUE(reused.isValid());
    EXPECT_FALSE(grandchild.isValid());
    EXPECT_NE(reused.getKey(), grandchild.getKey());

    tree.reset();
    EXPECT_FALSE(reused.isValid());

    try {
        (void)reused.getPosition();
        FAIL();
    } catch (const std::logic_error& error) {
        EXPECT_STREQ(error.what(), "The tree of the node is gone.");
    }
}

TEST_F(NodeTreeTest, DestroysChainsDeeperThanTheStackHolds) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D root = tree->add({.name = "root"});
    Node2D last = root;
    for (int level = 0; level < 300000; ++level) {
        last = last.add({});
    }

    std::size_t gone = 0;
    tree->destroyed.connect([&gone](const Node2D&) { ++gone; });
    root.destroy();

    EXPECT_EQ(gone, 300001U);
    EXPECT_FALSE(last.isValid());
    EXPECT_EQ(tree->size(), 0U);
}

TEST_F(NodeTreeTest, KeepsANodeThatTakesTheSlotOfANodeThatAListenerDestroyed) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D parent = tree->add({.name = "parent"});
    const Node2D child = parent.add({.name = "child"});
    Node2D fresh;
    // clang-format off
    (void)tree->onDestroyed(child, [&parent, &fresh, &tree](const Node2D&) {
        parent.destroy();
        fresh = tree->add({.name = "fresh"});
    });
    // clang-format on
    parent.destroy();

    EXPECT_FALSE(child.isValid());
    EXPECT_TRUE(fresh.isValid());
    EXPECT_EQ(fresh.getName(), "fresh");
    EXPECT_EQ(tree->size(), 1U);
}

TEST_F(NodeTreeTest, MovesManyNodesFromBuffersAndUpdatesLargeTreesInParallel) {
    test::EngineFixture fixture;
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    std::vector<Node2D> nodes;
    for (int index = 0; index < 6000; ++index) {
        const Node2D root = tree->add({.position = {static_cast<float>(index), 0.0F}});
        nodes.push_back(root.add({.position = {0.0F, 1.0F}}));
    }

    std::vector<float> values(nodes.size() * 3);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        values[index * 3] = 2.0F;
        values[index * 3 + 1] = 3.0F;
        values[index * 3 + 2] = 0.0F;
    }

    tree->writeTransforms(nodes, values);
    tree->update(0.0F, 1.0F, &fixture.engine().getJobs());

    std::vector<float> world(nodes.size() * 3);
    tree->readTransforms(nodes, world);
    EXPECT_FLOAT_EQ(world[0], 2.0F);
    EXPECT_FLOAT_EQ(world[(nodes.size() - 1) * 3], 5999.0F + 2.0F);
    EXPECT_FLOAT_EQ(world[(nodes.size() - 1) * 3 + 1], 3.0F);
    EXPECT_THROW(tree->writeTransforms(nodes, std::span<const float>(values).first(3)), std::invalid_argument);
}

TEST_F(NodeTreeTest, DrawsVisibleNodesAndCullsTheOthers) {
    test::EngineFixture fixture;
    const haylen::graphics::Texture texture = fixture.engine().getGraphics().createTexture(haylen::graphics::Image(16, 16, haylen::math::Color::white()));
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D row = tree->add({});
    for (int index = 0; index < 10; ++index) {
        row.add({.position = {static_cast<float>(index) * 400.0F, 0.0F}, .content = {.value = haylen::graphics2d::Sprite{.texture = texture}}});
    }

    Node2D hidden = tree->add({.visible = false});
    hidden.add({.content = {.value = haylen::graphics2d::Sprite{.texture = texture}}});

    haylen::graphics2d::Camera camera;
    camera.anchor = haylen::graphics2d::Camera::Anchor::TopLeft;
    std::size_t inside = 0;
    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginWorld(camera);
        const haylen::math::Rect view = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().getCanvasBounds();
        for (int index = 0; index < 10; ++index) {
            inside += view.intersects(haylen::math::Rect::fromCenter({static_cast<float>(index) * 400.0F, 0.0F}, {16.0F, 16.0F})) ? 1U : 0U;
        }

        tree->draw(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer());
    });
    // clang-format on

    EXPECT_GT(inside, 0U);
    EXPECT_LT(inside, 10U);
    EXPECT_EQ(tree->getDrawnCount(), inside);
    EXPECT_EQ(tree->getCulledCount(), 10U - inside);
    EXPECT_EQ(stats.sprites, inside);
    EXPECT_EQ(stats.drawCalls, 1U);
}

TEST_F(NodeTreeTest, FollowsBodiesBetweenSteps) {
    haylen::physics2d::World world({.gravity = {0.0F, 0.0F}, .interpolate = true});
    haylen::physics2d::Body body = world.createBody({.type = haylen::physics2d::Body::Type::Kinematic, .position = {0.0F, 0.0F}, .velocity = {600.0F, 0.0F}});
    world.step(0.1F);
    world.step(0.1F);

    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    const Node2D parent = tree->add({.position = {100.0F, 0.0F}});
    Node2D follower = parent.add({});
    follower.follow(body);
    tree->update(0.0F, 0.5F);

    // Halfway between the steps the body is at 90 in the world, so 10 to the left of its parent.
    test::VectorExpectations::expectNear(follower.toWorld({}), {90.0F, 0.0F});
    test::VectorExpectations::expectNear(follower.getPosition(), {-10.0F, 0.0F});
    EXPECT_EQ(follower.getFollowed(), body);

    follower.follow({});
    world.step(0.1F);
    tree->update(0.0F, 1.0F);
    test::VectorExpectations::expectNear(follower.toWorld({}), {90.0F, 0.0F});
}

// A parent scaled to nothing has no inside, so a follower keeps its place in it until the parent grows again, and a point of the world has no place in it either.
TEST_F(NodeTreeTest, KeepsFollowersInPlaceUnderAParentScaledToNothing) {
    haylen::physics2d::World world({.gravity = {0.0F, 0.0F}});
    haylen::physics2d::Body body = world.createBody({.type = haylen::physics2d::Body::Type::Kinematic, .position = {50.0F, 0.0F}});

    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D parent = tree->add({.position = {100.0F, 0.0F}, .scale = {0.0F, 0.0F}});
    Node2D follower = parent.add({.position = {3.0F, 4.0F}});
    follower.follow(body);
    tree->update(0.0F);
    test::VectorExpectations::expectNear(follower.getPosition(), {3.0F, 4.0F});
    EXPECT_THROW(static_cast<void>(follower.toLocal({1.0F, 1.0F})), std::invalid_argument);

    parent.setScale({1.0F, 1.0F});
    tree->update(0.0F);
    tree->update(0.0F);
    test::VectorExpectations::expectNear(follower.getPosition(), {-50.0F, 0.0F});
}

TEST_F(NodeTreeTest, RejectsContentItCannotDraw) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    try {
        (void)tree->add({.content = {.value = haylen::graphics2d::Sprite{}}});
        FAIL();
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "A sprite node needs a texture.");
    }

    EXPECT_THROW((void)tree->add({.content = {.value = NodeContent::Text{.content = "Hello"}}}), std::invalid_argument);
    EXPECT_THROW((void)tree->add({.content = {.value = std::shared_ptr<haylen::particles2d::Emitter>()}}), std::invalid_argument);
    EXPECT_EQ(tree->size(), 0U);
}

TEST_F(NodeSerializerTest, InstantiatesPrefabsAndSavesSubtrees) {
    test::EngineFixture fixture({{"content/units/tank.png", png(32, 16)}});
    haylen::core::Engine& engine = fixture.engine();
    // clang-format off
    const NodeSerializer::Assets assets{
        .texture = [&engine](const std::string& path, haylen::graphics::Texture::Options options) { return engine.getAssets().load<graphics::Texture>("texture", path, graphics::TextureAssetOptions::write(options)); },
        .font = [&engine](const std::string& path) { return path.empty() ? engine.getService<text::FontLibrary>().getDefaultFont() : engine.getAssets().load<std::shared_ptr<text::Font>>("font", path); },
        .particles = {},
    };
    // clang-format on
    // clang-format off
    const Prefab prefab = Prefab::parse(haylen::core::Json::parse(R"({
        "name": "tank", "x": 10, "color": "#FF808080",
        "sprite": {"texture": "units/tank.png", "filter": "linear", "source": [0, 0, 16, 16], "pivotY": 1},
        "children": [
            {"name": "label", "y": -20, "text": {"text": "Tank", "size": 18, "anchor": [0.5, 1], "maxWidth": 60, "minScale": 0.5, "wrap": false, "lineHeight": "uniform"}},
            {"name": "turret", "rotation": 0.5, "layer": 1}
        ]
    })"));
    // clang-format on

    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    const Node2D tank = prefab.instantiate(*tree, {}, haylen::core::Json::parse(R"({"x": 300, "y": 40, "name": "first"})"), assets);
    EXPECT_EQ(tank.getName(), "first");
    test::VectorExpectations::expectNear(tank.getPosition(), {300.0F, 40.0F});
    EXPECT_EQ(tank.getSprite().texture.getOptions().filter, haylen::graphics::Texture::Filter::Linear);
    EXPECT_EQ(tank.getSprite().source, (haylen::math::Rect{0.0F, 0.0F, 16.0F, 16.0F}));
    EXPECT_EQ(tree->find("first/label").getContent().value.index(), 2U);
    EXPECT_FLOAT_EQ(tree->find("first/turret").getRotation(), 0.5F);

    const haylen::core::Json saved = NodeSerializer::save(tank, engine.getService<text::FontLibrary>().getDefaultFont());
    EXPECT_EQ(saved["sprite"]["texture"], "units/tank.png");
    EXPECT_FALSE(saved["children"][0]["text"].contains("font"));
    EXPECT_EQ(saved["children"][0]["text"]["minScale"], 0.5);
    EXPECT_EQ(saved["children"][0]["text"]["wrap"], false);
    EXPECT_EQ(saved["children"][0]["text"]["lineHeight"], "uniform");
    EXPECT_FALSE(saved.contains("visible"));
    const Node2D copy = NodeSerializer::load(*tree, {}, saved, assets);
    EXPECT_EQ(NodeSerializer::save(copy, engine.getService<text::FontLibrary>().getDefaultFont()), saved);

    const haylen::graphics::Texture made = engine.getGraphics().createTexture(haylen::graphics::Image(4, 4));
    const Node2D custom = tree->add({.name = "custom", .content = {.value = haylen::graphics2d::Sprite{.texture = made}}});
    EXPECT_THROW((void)NodeSerializer::save(custom, engine.getService<text::FontLibrary>().getDefaultFont()), std::invalid_argument);
}

TEST_F(NodeSerializerTest, NamesTheNodeAndTheKeyOfBadDescriptions) {
    // clang-format off
    const auto message = [](const char* text) {
        try {
            NodeSerializer::validate(haylen::core::Json::parse(text));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(message(R"({"name": "tank", "children": [{"name": "turret", "speed": 4}]})"), "The key \"speed\" of the node \"tank/turret\" is unknown.");
    EXPECT_EQ(message(R"({"name": "tank", "x": "left"})"), "The key \"x\" of the node \"tank\" must be a number.");
    EXPECT_EQ(message(R"({"name": "tank", "layer": 1e20})"), "The key \"layer\" of the node \"tank\" must be an integer from -2147483648 to 2147483647.");
    EXPECT_EQ(message(R"({"name": "tank", "sprite": {"texture": "a.png", "layer": 2.5}})"), "The key \"layer\" of the sprite of the node \"tank\" must be an integer from -2147483648 to 2147483647.");
    EXPECT_EQ(message(R"({"name": "tank", "sprite": {"texture": "a.png", "color": 3}})"), "The key \"color\" of the sprite of the node \"tank\" must be a color such as \"#FFFFFFFF\".");
    EXPECT_EQ(message(R"({"name": "tank", "sprite": {}})"), "The sprite of the node \"tank\" needs the path of its texture.");
    EXPECT_EQ(message(R"({"name": "tank", "sprite": {"texture": "a.png"}, "particles": "fire.particles"})"), "The node \"tank\" shows more than one of \"sprite\", \"text\", \"frame\" and \"particles\".");
    EXPECT_EQ(message(R"({"name": "tank", "frame": {"texture": "a.png", "fill": "wrap"}})"), "The key \"fill\" of the frame of the node \"tank\" must be \"stretch\" or \"tile\".");
    EXPECT_EQ(message(R"([1, 2])"), "The description of the node \"\" must be an object.");
    EXPECT_EQ(message(R"({"name": "tank", "text": {"text": "Tank", "minScale": 0}})"), "The key \"minScale\" of the text of the node \"tank\" must be above 0 and at most 1.");
    EXPECT_EQ(message(R"({"name": "tank", "text": {"text": "Tank", "lineHeight": "tall"}})"), "The key \"lineHeight\" of the text of the node \"tank\" must be \"natural\" or \"uniform\".");

    // A description nests only as deep as a Lua table of descriptions, so a hostile prefab never runs out of stack.
    haylen::core::Json deepest = haylen::core::Json{{"name", "n"}};
    std::string path = "n";
    for (int level = 1; level < NodeSerializer::kMaxDepth; ++level) {
        deepest = haylen::core::Json{{"name", "n"}, {"children", haylen::core::Json::array({deepest})}};
        path += "/n";
    }

    EXPECT_NO_THROW(NodeSerializer::validate(deepest));
    const haylen::core::Json deeper{{"name", "n"}, {"children", haylen::core::Json::array({deepest})}};
    EXPECT_EQ(message(deeper.dump().c_str()), "The description of the node \"" + path + "/n\" nests deeper than 64 levels.");

    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D node = tree->add({.name = "n"});
    for (int level = 0; level < NodeSerializer::kMaxDepth; ++level) {
        node = node.add({.name = "n"});
    }

    try {
        (void)NodeSerializer::save(tree->getRoots().front(), nullptr);
        FAIL() << "A tree deeper than a description was saved.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The description of the node \"" + path + "/n\" nests deeper than 64 levels.");
    }
}

} // namespace haylen::nodes2d
