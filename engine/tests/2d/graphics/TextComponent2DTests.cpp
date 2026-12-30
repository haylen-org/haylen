#include <gtest/gtest.h>

#include <format>
#include <memory>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/NodeDrawer2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Shaper.hpp"
#include "haylen/text/Shapers.hpp"
#include "haylen/text/Typesetter.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class TextComponent2DTest : public ::testing::Test {
  protected:
    // Counts the runs that the engine shapes and leaves each one to it.
    class CountingShaper final : public text::Shaper {
      public:
        [[nodiscard]] bool shape(const Source&, const text::Font::Run&, std::vector<Glyph>&) override {
            ++runs;
            return false;
        }

        int runs = 0;
    };

    // More texts than a font family keeps the layouts of.
    static constexpr int kTexts = 1200;

    [[nodiscard]] int draw(nodes2d::NodeTree2D& tree) {
        Camera2D camera;
        camera.anchor = Camera2D::Anchor::TopLeft;
        const int before = shaper->runs;
        // clang-format off
        static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<Renderer2D>().beginWorld(camera);
            EXPECT_EQ(engine.getService<Graphics2DPlugin>().drawTree(tree).drawn, static_cast<std::size_t>(kTexts));
        }));
        // clang-format on
        return shaper->runs - before;
    }

    test::EngineFixture fixture;
    std::shared_ptr<CountingShaper> shaper = std::make_shared<CountingShaper>();
};

TEST_F(TextComponent2DTest, LaysATextOutAgainOnlyOnceItChanges) {
    core::Engine& engine = fixture.engine();
    static_cast<void>(engine.getService<text::FontLibrary>().getTypesetter()->getShapers().add(shaper, {}));
    nodes::NodesPlugin& nodes = engine.getService<nodes::NodesPlugin>();
    const std::shared_ptr<nodes::World> world = nodes.createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    std::vector<nodes::Component> texts;
    for (int index = 0; index < kTexts; ++index) {
        texts.push_back(tree->add({.position = {10.0F, 10.0F}}).addComponent(nodes.getComponentTypes().find("text2d"), {{"text", std::format("Player {}", index)}}));
    }

    static_cast<void>(draw(*tree));
    EXPECT_EQ(draw(*tree), 0) << "A text that did not change was laid out again.";

    const int before = shaper->runs;
    texts.back().set("text", core::Variant::fromString("Winner"));
    EXPECT_GT(shaper->runs, before) << "The new text was not laid out.";
    EXPECT_EQ(draw(*tree), 0);
}

} // namespace haylen::graphics2d
