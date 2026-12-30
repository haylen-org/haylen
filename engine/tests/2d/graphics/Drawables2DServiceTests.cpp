#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "FlagPlugin.h"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/NodeDrawer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics2d {

// The components of a plugin of C draw between the sprites of the app, are picked, pointed at and left out of the view as they are, and no frame calls the plugin to draw them.
class Drawables2DServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string png() {
        const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(16, 16, 0xFFFFFFFFU);
        return {bytes.begin(), bytes.end()};
    }

    void SetUp() override {
        camera.anchor = Camera2D::Anchor::TopLeft;
    }

    nodes::Component add(const nodes2d::Node2D& node, std::string_view type, const core::Json& options = core::Json::object()) {
        return node.addComponent(plugin.getComponentTypes().find(type), options);
    }

    // Draws the tree in a frame that ran the phases of its components first.
    Renderer2D::Stats draw(debug::Picking* picking = nullptr) {
        // clang-format off
        return test::FrameRenderer::renderOnce(fixture, [this, picking](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginWorld(camera);
            renderer.setPicking(picking);
            const test::AllocationTracker tracker;
            result = engine.getService<Graphics2DPlugin>().drawTree(*tree);
            allocations = tracker.getAllocations();
            renderer.setPicking(nullptr);
        });
        // clang-format on
    }

    [[nodiscard]] const TestFlagsRecord& getRecord() const {
        return *flags.tell(flagsObject.self);
    }

    test::EngineFixture fixture{{{"content/units/tank.png", png()}}, nullptr, {.appPlugins = {{.id = "c-flags", .entry = &haylen_plugin_c_flags}}}};
    HaylenObject flagsObject = fixture.engine().findObject(core::Names::intern(TEST_FLAGS_SERVICE));
    const TestFlagsTable& flags = *static_cast<const TestFlagsTable*>(flagsObject.table);
    nodes::NodesPlugin& plugin = fixture.engine().getService<nodes::NodesPlugin>();
    std::shared_ptr<nodes::World> world = plugin.createWorld();
    std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    Camera2D camera;
    NodeDrawer2D::Result result;
    std::size_t allocations = 0;
};

TEST_F(Drawables2DServiceTest, DrawsBetweenTheSpritesInTheOrderOfTheTree) {
    static_cast<void>(add(tree->add({.position = {100.0F, 100.0F}}), "sprite2d", {{"texture", "units/tank.png"}}));
    static_cast<void>(add(tree->add({.position = {100.0F, 100.0F}}), "flag"));
    static_cast<void>(add(tree->add({.position = {110.0F, 100.0F}}), "sprite2d", {{"texture", "units/tank.png"}}));
    const Renderer2D::Stats stats = draw();
    EXPECT_EQ(result.drawn, 3U);
    EXPECT_EQ(stats.drawCalls, 3U) << "The flag parts the two sprites, which draw in one call side by side.";
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The plugin hands the drawing over once and records its list again only for a flag that changed, whatever the frames that draw it.
TEST_F(Drawables2DServiceTest, CallsThePluginOnlyForWhatChanges) {
    nodes::Component flag = add(tree->add({.position = {-100.0F, 100.0F}}), "flag");
    for (int frame = 0; frame < 5; ++frame) {
        static_cast<void>(draw());
    }

    EXPECT_EQ(getRecord().recordings, 1U);
    EXPECT_EQ(getRecord().drawings, 1U);
    EXPECT_EQ(result.culled, 1U) << "The flag of 40 units ends left of the view.";

    // A longer flag reaches into the view, which the tree learns from the list alone.
    flag.set("length", core::Variant::fromNumber(300.0));
    static_cast<void>(draw());
    EXPECT_EQ(getRecord().recordings, 2U);
    EXPECT_EQ(getRecord().drawings, 1U);
    EXPECT_EQ(result.drawn, 1U);
    EXPECT_EQ(result.culled, 0U);

    // A frame that repeats the one before allocates nothing.
    static_cast<void>(draw());
    static_cast<void>(draw());
    EXPECT_EQ(allocations, 0U);
}

// A flag that comes to life after the phases of its frame, by its options, a copy or a tree that goes back to a step, draws in that frame, so nobody sees a hole.
TEST_F(Drawables2DServiceTest, DrawsAComponentInTheFrameThatBringsItToLife) {
    nodes2d::Node2D node;
    nodes::NodeTree::State empty;
    tree->save(empty);
    // clang-format off
    const auto bring = [this](const std::function<void()>& change) {
        const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            const std::uint32_t runs = getRecord().runs;
            change();
            engine.getService<Renderer2D>().beginWorld(camera);
            result = engine.getService<Graphics2DPlugin>().drawTree(*tree);
            EXPECT_EQ(getRecord().runs, runs) << "No phase ran between the change and the draw.";
        });
        return stats.drawCalls;
    };
    // clang-format on

    // The flag of 90 units reaches into the view from a node 60 units left of it, which one of its first length does not.
    // clang-format off
    EXPECT_EQ(bring([&] {
        node = tree->add({.position = {-60.0F, 100.0F}});
        static_cast<void>(add(node, "flag", {{"length", 90}}));
    }), 1U);
    // clang-format on
    EXPECT_EQ(result.drawn, 1U);
    static_cast<void>(bring([&] { static_cast<void>(node.clone()); }));
    EXPECT_EQ(result.drawn, 2U);

    nodes::NodeTree::State step;
    tree->save(step);
    static_cast<void>(bring([&] { node.destroy(); }));
    EXPECT_EQ(result.drawn, 1U);
    static_cast<void>(bring([&] { tree->restore(step); }));
    EXPECT_EQ(result.drawn, 2U);

    // A game that predicts goes back several times in a frame, also to a step before its components.
    // clang-format off
    static_cast<void>(bring([&] {
        for (int turn = 0; turn < 3; ++turn) {
            tree->restore(empty);
            tree->restore(step);
        }
    }));
    // clang-format on
    EXPECT_EQ(result.drawn, 2U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The content that the plugin names takes picks and pointers, wherever the node stands.
TEST_F(Drawables2DServiceTest, TakesPicksAndPointersOnItsContent) {
    const nodes2d::Node2D node = tree->add({.position = {200.0F, 100.0F}, .scale = {2.0F, 2.0F}});
    static_cast<void>(add(node, "flag", {{"length", 90}}));
    static_cast<void>(add(node, "pointer2d"));
    debug::Picking picking;
    picking.select({.owner = debug::Picking::ownerOf(tree.get()), .item = node.getKey()});
    static_cast<void>(draw(&picking));
    ASSERT_TRUE(picking.getPlacement().has_value());
    const std::array<math::Vec2, 4>& outline = picking.getPlacement()->outline;
    EXPECT_FLOAT_EQ(outline[2].x - outline[0].x, 80.0F);
    EXPECT_FLOAT_EQ(outline[2].y - outline[0].y, 20.0F);

    const Graphics2DPlugin& graphics = fixture.engine().getService<Graphics2DPlugin>();
    const ui::PointerEvent aim{.id = 7, .kind = ui::PointerEvent::Kind::Move};
    EXPECT_TRUE(graphics.point(*tree, aim, {270.0F, 110.0F}));
    EXPECT_FALSE(graphics.point(*tree, aim, {300.0F, 110.0F}));
}

// A drawing without a list takes what the component showed away, and an object that is no component takes none.
TEST_F(Drawables2DServiceTest, TakesADrawingAway) {
    static_cast<void>(add(tree->add({.position = {100.0F, 100.0F}}), "flag"));
    EXPECT_EQ(draw().drawCalls, 1U);
    EXPECT_EQ(flags.lower(flagsObject.self, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(draw().drawCalls, 0U);
    EXPECT_EQ(flags.lowerNone(flagsObject.self, nullptr), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::graphics2d
