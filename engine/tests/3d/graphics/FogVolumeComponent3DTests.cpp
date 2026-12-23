#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Keeps the volumes of the `fogVolume3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class FogVolumeComponent3DTest : public ::testing::Test {
  protected:
    using Volume = lighting3d::FogVolume3D;

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// The volume lies around its node, whose scale stretches it without its fade, and hides and leaves with the node.
TEST_F(FogVolumeComponent3DTest, LiesAroundItsNodeWhileItsNodeIsOn) {
    nodes3d::Node3D node = tree->add({.position = {0.0F, 2.0F, 0.0F}, .scale = {2.0F, 1.0F, 3.0F}});
    nodes::Component smoke = node.addComponent(graphics().getFogVolumeType(), {{"shape", "ellipsoid"}, {"size", {4.0, 3.0, 2.0}}, {"fadeDistance", 0.5}});
    app.frames(1);
    ASSERT_EQ(world->getFogVolumeCount(), 1U);
    const Volume placed = world->getFogVolumes()[0].volume;
    EXPECT_EQ(placed.position, (math::Vec3{0.0F, 2.0F, 0.0F}));
    EXPECT_EQ(placed.size, (math::Vec3{8.0F, 3.0F, 6.0F}));
    EXPECT_EQ(placed.shape, Volume::Shape::Ellipsoid);
    EXPECT_FLOAT_EQ(placed.fadeDistance, 0.5F);

    // A node that stands still sends the world nothing.
    const std::uint64_t version = world->getFogVolumesVersion();
    app.frames(2);
    EXPECT_EQ(world->getFogVolumesVersion(), version);

    smoke.set("density", core::Variant::of(0.7F));
    app.frames(1);
    EXPECT_FLOAT_EQ(world->getFogVolumes()[0].volume.density, 0.7F);
    EXPECT_THROW(smoke.set("density", core::Variant::of(-1.0F)), std::invalid_argument);
    EXPECT_THROW(graphics().setFogVolume(tree->add({}).addComponent(graphics().getLightType()), {}), std::invalid_argument);
    EXPECT_FLOAT_EQ(graphics().getFogVolume(smoke).density, 0.7F);

    node.setEnabled(false);
    app.frames(1);
    EXPECT_FALSE(world->getFogVolumes()[0].volume.visible);

    node.destroy();
    app.frames(1);
    EXPECT_EQ(world->getFogVolumeCount(), 0U);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
