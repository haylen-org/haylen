#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "PatrolPlugin.h"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::navigation2d {

// Plugins of every language reach the meshes and the crowds of 2D that somebody hands over through `haylen.navigation2d.NavMeshes2D`, such as the patrols of a plugin of C.
class NavMeshes2DServiceTest : public ::testing::Test {
  protected:
    // A room of 400 by 400 units around the origin.
    [[nodiscard]] static std::shared_ptr<NavMesh2D> bake() {
        SourceGeometry2D source;
        source.addBox({0.0F, 0.0F}, {200.0F, 200.0F});
        return std::make_shared<NavMesh2D>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, NavMeshSettings2D()));
    }

    template <typename T> [[nodiscard]] HaylenInstance getInstance(T* object) {
        return {.type = app.engine().getTypes().get<T>().getId(), .pointer = object};
    }

    [[nodiscard]] HaylenResult join(HaylenInstance walked, HaylenInstance crossed, float& length) {
        const HaylenObject patrols = app.engine().findObject(core::Names::intern(TEST_PATROLS_SERVICE));
        return static_cast<const TestPatrolsTable*>(patrols.table)->join2D(patrols.self, walked, crossed, {-100.0F, 0.0F}, {100.0F, 0.0F}, &length, &failure);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-patrols", .entry = &haylen_plugin_c_patrols}}}};
    std::shared_ptr<NavMesh2D> mesh = bake();
    std::shared_ptr<Crowd2D> crowd = std::make_shared<Crowd2D>(*mesh);
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

// The mesh comes from its file through the assets of the contract, as a plugin loads it, or from the app.
TEST_F(NavMeshes2DServiceTest, APluginAsksTheMeshForAWayAndPutsAnAgentOnIt) {
    float length = 0.0F;
    app.package().setFile("content/levels/room.navmesh2d", mesh->encode());
    const auto assets = app.engine().getClient<assets::AssetsClient>();
    const HaylenHandle room = assets.load("", "levels/room.navmesh2d", {}, 0);
    ASSERT_EQ(join(assets.getValue(room), getInstance(crowd.get()), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 200.0F, 0.1F);
    assets.release(room);
    static_cast<void>(crowd->removeAgent(crowd->getAgents().front()));

    length = 0.0F;
    ASSERT_EQ(join(getInstance(mesh.get()), getInstance(crowd.get()), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 200.0F, 0.1F);

    // The plugin released what it shared, so the app alone holds its mesh and its crowd again.
    EXPECT_EQ(mesh.use_count(), 1);
    EXPECT_EQ(crowd.use_count(), 1);
    ASSERT_EQ(crowd->getAgentCount(), 1U);
    for (int step = 0; step < 40; ++step) {
        crowd->step(0.1F);
    }

    EXPECT_LT(math::Vec2::distance(crowd->getPosition(crowd->getAgents().front()), {100.0F, 0.0F}), 10.0F);
}

TEST_F(NavMeshes2DServiceTest, RefusesAnObjectOfAnotherType) {
    float length = 0.0F;
    EXPECT_EQ(join(getInstance(crowd.get()), getInstance(crowd.get()), length), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(message, "The object is no navigation mesh. Pass an object of the registered type \"NavMesh2D\".");
}

} // namespace haylen::navigation2d
