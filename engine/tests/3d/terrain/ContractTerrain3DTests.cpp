#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "DiggerPlugin.h"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// A plugin of C digs in the terrain of a component, on which the bodies of a scene stand.
class ContractTerrain3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr float kGround = 5.0F;

    void SetUp() override {
        const auto terrain = std::make_shared<Terrain3D>(Terrain3D::Options{.resolution = 65, .size = 64.0F, .height = 40.0F, .chunkCells = 8});
        terrain->setHeights(std::vector<float>(65U * 65U, kGround));
        const Terrain3DPlugin& terrains = app.engine().getService<Terrain3DPlugin>();
        terrains.setTerrain(node.addComponent(terrains.getTerrainType(), {{"collider", true}}), terrain);
        object = app.engine().findObject(core::Names::intern(TEST_DIGGER_SERVICE));
    }

    [[nodiscard]] const TestDiggerTable& getDigger() const {
        return *static_cast<const TestDiggerTable*>(object.table);
    }

    [[nodiscard]] HaylenResult readHeight(float x, float z, float& height) {
        return getDigger().getHeight(object.self, tree->getKey(), node.getKey(), x, z, &height, &error);
    }

    // The distance that a ray of the plugin falls from 100 meters, or nothing over a hole.
    [[nodiscard]] std::optional<float> drop(float x, float z) {
        bool hit = false;
        float distance = 0.0F;
        EXPECT_EQ(getDigger().drop(object.self, tree->getKey(), node.getKey(), x, z, &hit, &distance, &error), HAYLEN_RESULT_OK) << refusal;
        return hit ? std::optional(distance) : std::nullopt;
    }

    // Steps the physics world and plays frames until a ray that falls there meets the ground at the height, or none for nothing.
    [[nodiscard]] bool collidesAt(float x, float z, std::optional<float> height) {
        for (int step = 0; step < 600; ++step) {
            const std::optional<physics3d::RaycastHit3D> hit = physics->raycast(math::Ray3D{{x, 100.0F, z}, {0.0F, -1.0F, 0.0F}});
            if (hit.has_value() == height.has_value() && (!hit || std::abs(hit->hit.point.y - *height) < 0.01F)) {
                return true;
            }

            physics->step(kStep);
            app.frames(1, kStep);
        }

        return false;
    }

    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<ContractTerrain3DTest*>(user)->refusal.assign(message.data, message.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-digger", .entry = &haylen_plugin_c_digger}}}};
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<physics3d::PhysicsWorld3D> physics = app.engine().getService<physics3d::Physics3DPlugin>().getWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    nodes3d::Node3D node = tree->add({});
    HaylenObject object{};
    std::string refusal;
    HaylenError error{.user = this, .write = &keep};
};

TEST_F(ContractTerrain3DTest, ATrenchOfAPluginLowersTheGroundThatBodiesStandOnUntilItIsFilled) {
    ASSERT_TRUE(collidesAt(31.1F, 31.1F, kGround));
    ASSERT_EQ(getDigger().dig(object.self, tree->getKey(), node.getKey(), 31, 31, 2.0F, &error), HAYLEN_RESULT_OK) << refusal;
    float height = 0.0F;
    ASSERT_EQ(readHeight(31.0F, 33.0F, height), HAYLEN_RESULT_OK) << refusal;
    EXPECT_FLOAT_EQ(height, kGround - 2.0F);
    ASSERT_EQ(readHeight(28.0F, 31.0F, height), HAYLEN_RESULT_OK) << refusal;
    EXPECT_FLOAT_EQ(height, kGround);
    EXPECT_EQ(readHeight(32.0F, 32.0F, height), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_FALSE(drop(32.1F, 32.1F));
    EXPECT_TRUE(collidesAt(32.1F, 32.1F, std::nullopt));

    ASSERT_EQ(getDigger().fill(object.self, tree->getKey(), node.getKey(), &error), HAYLEN_RESULT_OK) << refusal;
    EXPECT_NEAR(drop(32.1F, 32.1F).value_or(0.0F), 100.0F - kGround, 1e-4F);
    EXPECT_TRUE(collidesAt(32.1F, 32.1F, kGround));

    EXPECT_EQ(getDigger().dig(object.self, tree->getKey(), node.getKey(), 63, 31, 2.0F, &error), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(refusal, "A region of a terrain holds one sample at least and lies within its 65 samples on a side.");
}

} // namespace haylen::terrain3d
