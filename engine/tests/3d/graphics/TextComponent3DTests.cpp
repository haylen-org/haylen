#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows the `text3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class TextComponent3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    // The instances of the parts reach the world when a view draws it.
    void play() {
        app.frames(1);
        world->prepareParts();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// A text shows at its node in the default font, changes with its values, takes a family made in code and leaves with its node.
TEST_F(TextComponent3DTest, ShowsItsTextAtItsNode) {
    nodes3d::Node3D node = tree->add({.position = {0.0F, 2.0F, 0.0F}});
    nodes::Component text = node.addComponent(graphics().getTextType(), {{"text", "Dock"}, {"billboard", "spherical"}, {"outlineWidth", 2.0}});
    play();
    ASSERT_EQ(world->size(), 1U);
    EXPECT_EQ(world->getInstances().transforms[0].getTranslation().y, 2.0F);
    EXPECT_EQ(world->getInstances().materials[0].size(), 2U);

    text.set("outlineWidth", core::Variant::of(0.0));
    play();
    EXPECT_EQ(world->getInstances().materials[0].size(), 1U);

    const auto family = std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = app.engine().getService<text::FontLibrary>().getMonospaceFont()});
    const float width = world->getInstances().meshes[0].getBox().max.x;
    graphics().setFamily(text, family);
    play();
    EXPECT_NE(world->getInstances().meshes[0].getBox().max.x, width);

    EXPECT_THROW(graphics().setFamily(text, nullptr), std::invalid_argument);
    EXPECT_THROW(graphics().setFamily(node.addComponent(graphics().getMeshType()), family), std::invalid_argument);

    node.destroy();
    play();
    EXPECT_EQ(world->size(), 0U);
}

} // namespace haylen::graphics3d
