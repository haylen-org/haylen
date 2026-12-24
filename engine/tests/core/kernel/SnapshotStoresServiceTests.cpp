#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>

#include "ReplayPlugin.h"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/SnapshotPartClient.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/TreesClient.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

// A plugin of any language keeps the states of a simulation of its own apart from the snapshots of the app, with the parts that the services make of the objects of the engine.
class SnapshotStoresServiceTest : public ::testing::Test {
  protected:
    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    [[nodiscard]] nodes::NodesPlugin& nodes() {
        return app.engine().getService<nodes::NodesPlugin>();
    }

    [[nodiscard]] HaylenResult replay(TestReplaysDimension dimension, std::uint64_t tree, TestReplaysHashes& hashes) {
        return static_cast<const TestReplaysTable*>(replays.table)->replay(replays.self, dimension, tree, &hashes, &failure);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-replays", .entry = &haylen_plugin_c_replays}}}};
    std::shared_ptr<nodes::World> world = nodes().createWorld();
    HaylenObject replays = app.engine().findObject(Names::intern(TEST_REPLAYS_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

// A crate falls on the ground in both dimensions, so the steps that play again change it by its contacts too.
TEST_F(SnapshotStoresServiceTest, APluginOfCTakesAWorldOfPhysicsBackAndPlaysItsStepsAgain) {
    auto& physics2D = app.engine().getService<physics2d::Physics2DPlugin>();
    const std::shared_ptr<physics2d::PhysicsWorld2D> flat = physics2D.getWorld(*world);
    const auto square = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{.size = {40.0F, 40.0F}});
    static_cast<void>(flat->addBody({.type = physics2d::Body2D::Type::Static, .shape = square}));
    static_cast<void>(flat->addBody({.shape = square, .position = {10.0F, -40.5F}, .linearVelocity = {0.0F, 200.0F}}));

    auto& physics3D = app.engine().getService<physics3d::Physics3DPlugin>();
    const std::shared_ptr<physics3d::PhysicsWorld3D> deep = physics3D.getWorld(*world);
    const auto cube = physics3D.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}});
    static_cast<void>(deep->addBody({.type = physics3d::Body3D::Type::Static, .shape = cube}));
    static_cast<void>(deep->addBody({.shape = cube, .position = {0.2F, 1.05F, 0.0F}, .linearVelocity = {0.0F, -4.0F, 0.0F}}));

    struct Case {
        TestReplaysDimension dimension;
        std::uint64_t tree;
    };
    for (const Case& played : {Case{TEST_REPLAYS_DIMENSION_2D, world->getTree<nodes2d::NodeTree2D>()->getKey()}, Case{TEST_REPLAYS_DIMENSION_3D, world->getTree<nodes3d::NodeTree3D>()->getKey()}}) {
        SCOPED_TRACE(played.dimension == TEST_REPLAYS_DIMENSION_2D ? "2D" : "3D");
        TestReplaysHashes hashes{};
        ASSERT_EQ(replay(played.dimension, played.tree, hashes), HAYLEN_RESULT_OK) << message;
        EXPECT_NE(hashes.start, hashes.played);
        EXPECT_EQ(hashes.played, hashes.again);
    }

    EXPECT_FALSE(app.engine().getSnapshots().hasStep(0));
}

// A part that a plugin holds past the end of its tree fails with a sentence, and reaches no tree that is gone.
TEST_F(SnapshotStoresServiceTest, APartOfATreeThatEndedFails) {
    const auto trees = app.engine().getClient<nodes::TreesClient>();
    const SnapshotPartClient part = trees.makeSnapshotPart(world->getTree<nodes2d::NodeTree2D>()->getKey(), 0);
    static_cast<void>(part.save(0));
    world->destroy();
    world.reset();
    try {
        part.restore(0);
        FAIL() << "The part of a tree that ended took it back.";
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_FAILED);
        EXPECT_STREQ(error.what(), "The tree of a part of the snapshots ended. Remove its part when it ends.");
    }
}

} // namespace haylen::core
