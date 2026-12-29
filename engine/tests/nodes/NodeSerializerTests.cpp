#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::nodes {

class NodeSerializerTest : public ::testing::Test {
  protected:
    NodeSerializerTest() : fixture({{"content/units/tank.png", png(32, 16)}, {"content/units/jeep.png", png(24, 8)}, {"haylen-asset-ids.json", R"({"ids": {"jeep": "units/jeep.png"}})"}}) {}

    [[nodiscard]] static std::string png(int width, int height) {
        const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(width, height, 0xFFFFFFFFU);
        return {bytes.begin(), bytes.end()};
    }

    // Returns the message that a description raises as it loads into a tree of 2D nodes, or an empty text when it loads.
    [[nodiscard]] std::string loadMessage(const char* text) {
        const std::shared_ptr<nodes::World> world = getNodes().createWorld();
        const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
        try {
            static_cast<void>(NodeSerializer::load(*tree, {}, core::Json::parse(text), getNodes().getComponentTypes(), getNodes().getPrefabKinds()));
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(tree->size(), 0U);
            return error.what();
        }

        return {};
    }

    [[nodiscard]] NodesPlugin& getNodes() {
        return fixture.engine().getService<NodesPlugin>();
    }

    test::EngineFixture fixture;
};

TEST_F(NodeSerializerTest, InstantiatesPrefabsAndSavesSubtreesWithTheirComponents) {
    // clang-format off
    const Prefab prefab = Prefab::parse(core::Json::parse(R"({
        "dimension": 2, "name": "tank", "x": 10, "color": "#FF808080", "data": {"armor": 3},
        "components": {"sprite2d": {"texture": "units/tank.png", "filter": "linear", "source": [0, 0, 16, 16], "pivot": [0.5, 1]}},
        "children": [
            {"name": "label", "y": -20, "components": {"text2d": {"text": "Tank", "size": 18, "maxWidth": 60, "minScale": 0.5, "wrap": false, "lineHeight": "uniform"}}},
            {"name": "turret", "rotation": 0.5, "layer": 1, "tags": ["weapon"]}
        ]
    })"));
    // clang-format on
    EXPECT_EQ(prefab.getDimension(), Dimension::TwoD);

    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D tank = nodes2d::Node2D::from(prefab.instantiate(*tree, {}, core::Json::parse(R"({"x": 300, "y": 40, "name": "first"})"), getNodes().getComponentTypes(), getNodes().getPrefabKinds()));
    EXPECT_EQ(tank.getName(), "first");
    test::VectorExpectations::expectNear(tank.getPosition(), {300.0F, 40.0F});
    EXPECT_EQ(tank.getData()["armor"], 3);
    const Component sprite = tank.findComponent(getNodes().getComponentTypes().find("sprite2d"));
    const graphics2d::Graphics2DPlugin& graphics = fixture.engine().getService<graphics2d::Graphics2DPlugin>();
    EXPECT_EQ(graphics.getSprite(sprite).texture.getOptions().filter, graphics::Texture::Filter::Linear);
    EXPECT_EQ(graphics.getSprite(sprite).source, (math::Rect2D{0.0F, 0.0F, 16.0F, 16.0F}));
    EXPECT_FLOAT_EQ(nodes2d::Node2D::from(tree->find("first/turret")).getRotation(), 0.5F);
    EXPECT_TRUE(tree->find("first/turret").hasTag("weapon"));

    // A saved subtree loads into the same description, and leaves out the values that equal their defaults.
    const core::Json saved = NodeSerializer::save(tank);
    EXPECT_EQ(saved["dimension"], 2);
    EXPECT_EQ(saved["components"]["sprite2d"]["texture"], "units/tank.png");
    EXPECT_EQ(saved["children"][0]["components"]["text2d"]["lineHeight"], "uniform");
    EXPECT_FALSE(saved.contains("visible"));
    const Node copy = NodeSerializer::load(*tree, {}, saved, getNodes().getComponentTypes(), getNodes().getPrefabKinds());
    EXPECT_EQ(NodeSerializer::save(copy), saved);
}

// The color of a node multiplies those of everything under it, so its file may not cut one brighter than white to eight bits a channel.
TEST_F(NodeSerializerTest, KeepsTheColorOfANodeBrighterThanWhite) {
    const math::Color bright{.r = 6.5F, .g = 2.0F, .b = 0.3F, .a = 1.0F};
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D lamp = tree->add({.name = "lamp", .color = bright});
    const Node copy = NodeSerializer::load(*tree, {}, core::Json::parse(NodeSerializer::save(lamp).dump()), getNodes().getComponentTypes(), getNodes().getPrefabKinds());
    EXPECT_EQ(nodes2d::Node2D::from(copy).getColor(), bright);
}

TEST_F(NodeSerializerTest, LoadsAssetsByTheirIdsAndSavesTheIdOfEveryAssetThatHasOne) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const Node byId = NodeSerializer::load(*tree, {}, core::Json::parse(R"({"dimension": 2, "components": {"sprite2d": {"texture": "id:jeep"}}})"), getNodes().getComponentTypes(), getNodes().getPrefabKinds());
    const Node byPath = NodeSerializer::load(*tree, {}, core::Json::parse(R"({"dimension": 2, "components": {"sprite2d": {"texture": "units/jeep.png"}}})"), getNodes().getComponentTypes(), getNodes().getPrefabKinds());
    const graphics2d::Graphics2DPlugin& graphics = fixture.engine().getService<graphics2d::Graphics2DPlugin>();
    const Component sprite = byId.findComponent(getNodes().getComponentTypes().find("sprite2d"));
    EXPECT_EQ(graphics.getSprite(sprite).texture.getWidth(), 24);

    // A saved file keeps the id of an asset that has one, so the asset moves without breaking it, and the path of any other.
    EXPECT_EQ(NodeSerializer::save(byId)["components"]["sprite2d"]["texture"], "id:jeep");
    EXPECT_EQ(NodeSerializer::save(byPath)["components"]["sprite2d"]["texture"], "id:jeep");
}

TEST_F(NodeSerializerTest, SavesAndLoadsTheNodesOf3D) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    const nodes3d::Node3D lamp = tree->add({.name = "lamp", .position = {1.0F, 2.0F, 3.0F}, .layers = 5U, .isStatic = true});
    static_cast<void>(lamp.add({.name = "bulb", .scale = {2.0F, 2.0F, 2.0F}}));

    const core::Json saved = NodeSerializer::save(lamp);
    EXPECT_EQ(saved["dimension"], 3);
    EXPECT_EQ(saved["position"], core::Json::array({1.0, 2.0, 3.0}));
    EXPECT_EQ(saved["static"], true);
    const Node copy = NodeSerializer::load(*tree, {}, saved, getNodes().getComponentTypes(), getNodes().getPrefabKinds());
    EXPECT_EQ(NodeSerializer::save(copy), saved);
    EXPECT_EQ(loadMessage(saved.dump().c_str()), "The description holds 3D nodes, and the tree holds 2D nodes.");
}

TEST_F(NodeSerializerTest, KeepsACameraWithoutAFarPlaneInTheTextOfASavedNode) {
    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    const std::shared_ptr<const ComponentType> camera = getNodes().getComponentTypes().find("camera3d");
    const nodes3d::Node3D eye = tree->add({.name = "eye"});
    eye.addComponent(camera).set("farPlane", core::Variant::fromNumber(std::numeric_limits<double>::infinity()));

    const std::string text = NodeSerializer::save(eye).dump();
    const Node copy = NodeSerializer::load(*tree, {}, core::Json::parse(text), getNodes().getComponentTypes(), getNodes().getPrefabKinds());
    EXPECT_EQ(copy.findComponent(camera).get("farPlane").getNumber(), std::numeric_limits<double>::infinity());
}

TEST_F(NodeSerializerTest, NamesTheNodeAndTheKeyOfBadDescriptions) {
    EXPECT_EQ(loadMessage(R"({"dimension": 2, "name": "tank", "children": [{"name": "turret", "speed": 4}]})"), "The key \"speed\" of the node \"tank/turret\" is unknown to 2D nodes.");
    EXPECT_EQ(loadMessage(R"({"dimension": 2, "name": "tank", "x": "left"})"), "The key \"x\" of the node \"tank\" must be a number.");
    EXPECT_EQ(loadMessage(R"({"dimension": 2, "name": "tank", "layer": 1e20})"), "The key \"layer\" of the node \"tank\" must be an integer from -2147483648 to 2147483647.");
    EXPECT_EQ(loadMessage(R"({"dimension": 2, "name": "tank", "components": {"wheel": {}}})"), "The node \"tank\" holds a \"wheel\" component, and no component type has that name. Register it in the component types of the nodes plugin.");
    EXPECT_EQ(loadMessage(R"({"dimension": 2, "name": "tank", "components": {"sprite2d": {"speed": 1}}})"), "The \"sprite2d\" component of the node \"tank\" has no option \"speed\".");
    EXPECT_EQ(loadMessage(R"({"dimension": 2, "name": "tank", "components": {"text2d": {"size": 1e39}}})"), "The property \"size\" of the \"text2d\" component does not fit. The number 1e+39 lies outside the numbers from -3.4028234663853e+38 to 3.4028234663853e+38 that the engine holds.");
    EXPECT_EQ(loadMessage(R"({"name": "tank"})"), "The root of a description of nodes names its \"dimension\", 2 or 3.");
    EXPECT_EQ(loadMessage(R"([1, 2])"), "A description of nodes must be an object.");

    // A description nests only as deep as a Lua table of descriptions, so a hostile prefab never runs out of stack.
    core::Json deepest = core::Json{{"name", "n"}};
    std::string path = "n";
    for (int level = 1; level < NodeSerializer::kMaxDepth; ++level) {
        deepest = core::Json{{"name", "n"}, {"children", core::Json::array({deepest})}};
        path += "/n";
    }

    core::Json deeper{{"dimension", 2}, {"name", "n"}, {"children", core::Json::array({deepest})}};
    EXPECT_EQ(loadMessage(deeper.dump().c_str()), "The description of the node \"" + path + "/n\" nests deeper than 64 levels.");
    deepest["dimension"] = 2;
    EXPECT_NO_THROW(NodeSerializer::validate(deepest));

    const std::shared_ptr<nodes::World> world = getNodes().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    nodes2d::Node2D node = tree->add({.name = "n"});
    for (int level = 0; level < NodeSerializer::kMaxDepth; ++level) {
        node = node.add({.name = "n"});
    }

    try {
        static_cast<void>(NodeSerializer::save(tree->getRoots().front()));
        FAIL() << "A tree deeper than a description was saved.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The description of the node \"" + path + "/n\" nests deeper than 64 levels.");
    }
}

} // namespace haylen::nodes
