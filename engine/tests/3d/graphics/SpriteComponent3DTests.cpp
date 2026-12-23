#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// Shows the `sprite3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class SpriteComponent3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::string png(int width, int height) {
        const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(width, height, 0xFFFFFFFFU);
        return {bytes.begin(), bytes.end()};
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    // The instances of the parts reach the world when a view draws it.
    void play() {
        app.frames(1);
        world->prepareParts();
    }

    test::EngineFixture app{{{"content/units/tank.png", png(16, 8)}}};
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// A sprite follows its node, leaves the world while its node is off or it has no texture, and leaves for good with its node.
TEST_F(SpriteComponent3DTest, ShowsItsTextureAtItsNode) {
    nodes3d::Node3D node = tree->add({.position = {1.0F, 0.0F, 0.0F}});
    nodes::Component sprite = node.addComponent(graphics().getSpriteType(), {{"texture", "units/tank.png"}, {"pixelsPerMeter", 8.0}, {"source", {8.0, 0.0, 8.0, 8.0}}});
    play();
    ASSERT_EQ(world->size(), 1U);
    EXPECT_EQ(world->getInstances().transforms[0].getTranslation(), (math::Vec3{1.0F, 0.0F, 0.0F}));
    EXPECT_EQ(world->getInstances().customData[0], (math::Vec4{0.5F, 0.0F, 0.5F, 1.0F}));

    node.setPosition({2.0F, 0.0F, 0.0F});
    sprite.set("source", core::Variant::of(math::Vec4{}));
    play();
    EXPECT_EQ(world->getInstances().transforms[0].getTranslation().x, 2.0F);
    EXPECT_EQ(world->getInstances().customData[0], (math::Vec4{0.0F, 0.0F, 1.0F, 1.0F}));

    node.setEnabled(false);
    play();
    EXPECT_EQ(world->size(), 0U);
    node.setEnabled(true);
    play();
    EXPECT_EQ(world->size(), 1U);

    node.destroy();
    play();
    EXPECT_EQ(world->size(), 0U);
    EXPECT_EQ(world->getPartCount(), 0U);
}

// A texture made in code shows until the component names a path again, a clone shows it too, and options that fail keep the sprite as it was.
TEST_F(SpriteComponent3DTest, ShowsATextureThatCodeGives) {
    nodes3d::Node3D node = tree->add({});
    nodes::Component sprite = node.addComponent(graphics().getSpriteType());
    play();
    EXPECT_EQ(world->size(), 0U);

    graphics().setTexture(sprite, app.engine().getGraphics().createTexture(graphics::Image(4, 4)));
    static_cast<void>(node.clone());
    play();
    EXPECT_EQ(world->size(), 2U);

    EXPECT_THROW(sprite.set("pixelsPerMeter", core::Variant::of(-1.0)), std::invalid_argument);
    EXPECT_EQ(sprite.get("pixelsPerMeter").getNumber(), 100.0);
    EXPECT_THROW(graphics().setTexture(tree->add({}).addComponent(graphics().getMeshType()), {}), std::invalid_argument);

    nodesWorld->destroy();
    app.frames(1);
    EXPECT_EQ(world->getPartCount(), 0U);
}

} // namespace haylen::graphics3d
