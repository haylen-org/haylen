#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "BakePlugin.h"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// A plugin of C brings the light that it baked into the world of a scene and asks that world for its light.
class ContractBakedLight3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        app.frames(1);
        object = app.engine().findObject(core::Names::intern(TEST_BAKE_SERVICE));
    }

    [[nodiscard]] const TestBakeTable& getBake() const {
        return *static_cast<const TestBakeTable*>(object.table);
    }

    [[nodiscard]] TestBakeLight sample(math::Vec3 point, math::Vec3 normal) {
        TestBakeLight light{};
        EXPECT_EQ(getBake().sample(object.self, tree->getKey(), {point.x, point.y, point.z}, {normal.x, normal.y, normal.z}, &light, &error), HAYLEN_RESULT_OK);
        return light;
    }

    static void fail(void*, HaylenString message, HaylenString) {
        ADD_FAILURE() << std::string(message.data, message.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-bake", .entry = &haylen_plugin_c_bake}}}};
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = app.engine().getService<Graphics3DPlugin>().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    HaylenObject object{};
    HaylenError error{.user = nullptr, .write = &fail};
};

// The light turns with the node of its grid, fades over the blend distance and says when a grid whose light the renderer captures reaches the point too.
TEST_F(ContractBakedLight3DTest, TheProbesOfAPluginLightAPointAsTheirNodeTurnsThem) {
    const math::Vec3 middle{4.0F, 1.0F, 0.0F};
    const auto type = app.engine().getService<Graphics3DPlugin>().getLightProbeGridType();
    const nodes3d::Node3D node = tree->add({.position = middle, .rotation = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, math::Math::kPi * 0.5F)});
    static_cast<void>(node.addComponent(type, {{"size", {2.0, 2.0, 2.0}}, {"blendDistance", 1.0}}));
    ASSERT_EQ(getBake().lightGrid(object.self, tree->getKey(), node.getKey(), &error), HAYLEN_RESULT_OK);
    app.frames(1);

    // The quarter turn around the y axis takes the light from the x axis of the grid to the negative z axis of the world.
    lighting3d::LightHarmonics3D turned;
    turned.addLight({0.0F, 0.0F, -1.0F}, {1.0F, 0.0F, 0.0F}, 1.0F);
    for (const math::Vec3 normal : {math::Vec3{0.0F, 0.0F, -1.0F}, math::Vec3{0.6F, 0.0F, -0.8F}, math::Vec3{0.0F, 1.0F, 0.0F}}) {
        const TestBakeLight light = sample(middle, normal);
        EXPECT_NEAR(light.illuminance.x, turned.getIlluminance(normal).x, 1e-4F);
        EXPECT_FLOAT_EQ(light.illuminance.y, 0.0F);
        EXPECT_FLOAT_EQ(light.share, 1.0F);
        EXPECT_TRUE(light.complete);
    }

    const TestBakeLight outside = sample(middle + math::Vec3{0.0F, 1.5F, 0.0F}, {0.0F, 0.0F, -1.0F});
    EXPECT_NEAR(outside.share, 0.5F, 1e-5F);
    EXPECT_NEAR(outside.illuminance.x, turned.getIlluminance({0.0F, 0.0F, -1.0F}).x * 0.5F, 1e-4F);

    static_cast<void>(tree->add({.position = middle}).addComponent(type, {{"size", {8.0, 8.0, 8.0}}}));
    app.frames(1);
    EXPECT_TRUE(sample(middle, {0.0F, 1.0F, 0.0F}).complete);
    EXPECT_FALSE(sample(middle + math::Vec3{0.0F, 3.0F, 0.0F}, {0.0F, 1.0F, 0.0F}).complete);
}

TEST_F(ContractBakedLight3DTest, TheLampOfAPluginShinesByItsProfile) {
    ASSERT_EQ(getBake().addLamp(object.self, tree->getKey(), &error), HAYLEN_RESULT_OK);
    ASSERT_EQ(world->getLightCount(), 1U);
    const lighting3d::Light3D& lamp = world->getLights()[0];
    ASSERT_TRUE(lamp.profile);
    EXPECT_FLOAT_EQ(lamp.profile->getPeakIntensity(), 100.0F);
    EXPECT_FLOAT_EQ(lamp.profile->sample(0.0F, 0.0F), 1.0F);
    EXPECT_FLOAT_EQ(lamp.profile->sample(math::Math::kPi, 0.0F), 0.0F);
}

} // namespace haylen::graphics3d
