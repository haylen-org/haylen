#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows the decals of the `decal3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class DecalComponent3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// A decal joins the world in the next frame at the place of its node, whose scale stretches its box, follows its node, hides while its node is off or scaled to nothing and leaves with its node.
TEST_F(DecalComponent3DTest, ShowsAtItsNodeWhileItsNodeIsOn) {
    const math::Quat turned = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kHalfPi);
    nodes3d::Node3D node = tree->add({.position = {0.0F, 2.0F, 0.0F}, .rotation = turned, .scale = {2.0F, 1.0F, 3.0F}});
    static_cast<void>(node.addComponent(graphics().getDecalType(), {{"size", {1.0, 2.0, 0.5}}, {"roughness", 0.25}, {"region", {0.5, 0.0, 0.5, 1.0}}, {"order", 4}}));
    EXPECT_EQ(world->getDecalCount(), 0U);

    app.frames(1);
    ASSERT_EQ(world->getDecalCount(), 1U);
    const RenderWorld3D::DecalOptions shown = world->getDecals()[0].options;
    EXPECT_EQ(shown.position, (math::Vec3{0.0F, 2.0F, 0.0F}));
    EXPECT_NEAR(shown.rotation.x, turned.x, 1e-5F);
    EXPECT_FLOAT_EQ(shown.size.x, 2.0F);
    EXPECT_FLOAT_EQ(shown.size.y, 2.0F);
    EXPECT_FLOAT_EQ(shown.size.z, 1.5F);
    EXPECT_FALSE(shown.metallic);
    EXPECT_EQ(shown.roughness, 0.25F);
    EXPECT_EQ(shown.region, (math::Rect2D{0.5F, 0.0F, 0.5F, 1.0F}));
    EXPECT_EQ(shown.order, 4);
    EXPECT_TRUE(shown.visible);

    node.setPosition({3.0F, 2.0F, 0.0F});
    app.frames(1);
    EXPECT_FLOAT_EQ(world->getDecals()[0].options.position.x, 3.0F);

    node.setScale({1.0F, 0.0F, 1.0F});
    app.frames(1);
    EXPECT_FALSE(world->getDecals()[0].options.visible);
    node.setScale({1.0F, 1.0F, 1.0F});
    app.frames(1);
    EXPECT_TRUE(world->getDecals()[0].options.visible);

    node.setEnabled(false);
    app.frames(1);
    ASSERT_EQ(world->getDecalCount(), 1U);
    EXPECT_FALSE(world->getDecals()[0].options.visible);

    node.destroy();
    app.frames(1);
    EXPECT_EQ(world->getDecalCount(), 0U);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

// Options that fail keep the decal that the component had, and a texture made in code stays through a change of another property and reaches the copy of its node.
TEST_F(DecalComponent3DTest, KeepsItsOptionsAndTheTexturesMadeInCode) {
    const nodes3d::Node3D node = tree->add({});
    nodes::Component decal = node.addComponent(graphics().getDecalType());
    const graphics::Texture painted = app.engine().getGraphics().createTexture(2, 2, math::Color::white());
    graphics().setDecal(decal, {.baseColorTexture = painted, .order = 2});
    decal.set("coversColor", core::Variant::of(false));
    EXPECT_EQ(graphics().getDecal(decal).baseColorTexture, painted);
    EXPECT_FALSE(graphics().getDecal(decal).coversColor);
    EXPECT_EQ(graphics().getDecal(decal).order, 2);

    EXPECT_THROW(graphics().setDecal(decal, {.size = {0.0F, 1.0F, 1.0F}}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(tree->add({}).addComponent(graphics().getDecalType(), {{"maxAngle", -1.0}})), std::invalid_argument);
    EXPECT_THROW(graphics().setDecal(tree->add({}).addComponent(graphics().getLightType()), {}), std::invalid_argument);
    EXPECT_EQ(graphics().getDecal(decal).order, 2);

    static_cast<void>(node.clone());
    app.frames(1);
    ASSERT_EQ(world->getDecalCount(), 2U);
    EXPECT_EQ(world->getDecals()[0].options.baseColorTexture, painted);
    EXPECT_EQ(world->getDecals()[1].options.baseColorTexture, painted);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
