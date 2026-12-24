#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>

#include "LanternPlugin.h"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/lighting/Lighting2DClient.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::lighting2d {

// Plugins of every language light the nodes of the app through `haylen.nodes.Trees`, ask for the light at a point through `haylen.lighting2d.Lighting2D` and light a canvas of their own through `haylen.graphics2d.Canvases2D`, such as the lanterns of a plugin of C.
class Lighting2DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        lanternsObject = fixture.engine().findObject(core::Names::intern(TEST_LANTERNS_SERVICE));
    }

    [[nodiscard]] const TestLanternsTable& getLanterns() const {
        return *static_cast<const TestLanternsTable*>(lanternsObject.table);
    }

    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<std::string*>(user)->assign(message.data, message.size);
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-lanterns", .entry = &haylen_plugin_c_lanterns}}}};
    HaylenObject lanternsObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(Lighting2DServiceTest, APluginHangsALightOnANodeAndMeasuresWhatItLeaves) {
    const std::shared_ptr<nodes::World> world = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    nodes2d::Node2D hero = tree->add({.position = {100.0F, 0.0F}});
    std::uint64_t lantern = 0;
    ASSERT_EQ(getLanterns().hang(lanternsObject.self, tree->getKey(), hero.getKey(), 80.0F, &lantern, &failure), HAYLEN_RESULT_OK) << message;

    // The light stands where its node does, and the plugin hears what the app reads.
    const math::Vec2 point{140.0F, 0.0F};
    HaylenColor measured{};
    ASSERT_EQ(getLanterns().measure(lanternsObject.self, tree->getKey(), point.x, point.y, &measured, &failure), HAYLEN_RESULT_OK) << message;
    const math::Color seen = fixture.engine().getService<graphics2d::Graphics2DPlugin>().illuminate(*tree, math::Color::transparent(), point, {});
    EXPECT_GT(measured.r, 0.0F);
    EXPECT_EQ(core::ContractValues::fromC(measured), seen);

    hero.setPosition({1000.0F, 0.0F});
    ASSERT_EQ(getLanterns().measure(lanternsObject.self, tree->getKey(), point.x, point.y, &measured, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_FLOAT_EQ(measured.r, 0.0F);

    EXPECT_EQ(getLanterns().measure(lanternsObject.self, 0, point.x, point.y, &measured, &failure), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(message, "No world of the engine holds a 2D node tree with the key 0.");
}

TEST_F(Lighting2DServiceTest, APluginLightsACanvasOfItsOwn) {
    HaylenResult lit = HAYLEN_RESULT_FAILED;
    // clang-format off
    graphics2d::Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        lit = getLanterns().draw(lanternsObject.self, true, &failure);
    });
    // clang-format on
    EXPECT_EQ(lit, HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(stats.lights, 1U);
    EXPECT_EQ(stats.occluders, 1U);
    EXPECT_EQ(stats.shadows, 1U);

    HaylenResult plain = HAYLEN_RESULT_OK;
    // clang-format off
    stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine&) {
        plain = getLanterns().draw(lanternsObject.self, false, &failure);
    });
    // clang-format on
    EXPECT_EQ(plain, HAYLEN_RESULT_INVALID);
    EXPECT_NE(message.find("Lights can only be drawn in a lit canvas"), std::string::npos) << message;
    EXPECT_EQ(stats.lights, 0U);
}

// A mask past the 8 light masks of the draws fails instead of losing its high bits.
TEST_F(Lighting2DServiceTest, RefusesALightMaskThatNoDrawTakes) {
    const std::shared_ptr<nodes::World> world = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::uint64_t tree = world->getTree<nodes2d::NodeTree2D>()->getKey();
    const auto lighting = fixture.engine().getClient<Lighting2DClient>();
    try {
        static_cast<void>(lighting.illuminate(tree, {}, {.lightMask = 256}));
        FAIL() << "A light mask of 9 bits answered.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::lighting2d
