#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "WalkerPlugin.h"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/Characters2DClient.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Plugins of every language walk characters through the 2D physics of the app through `haylen.physics2d.Characters2D`, over a ground whose top is at 300 with y down.
class ContractCharacters2DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = app.engine().getService<Physics2DPlugin>().getWorld(*nodesWorld);
        static_cast<void>(world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {4000.0F, 40.0F}}), .position = {0.0F, 320.0F}}));
        tree = nodesWorld->getTree<nodes2d::NodeTree2D>()->getKey();
        walkerObject = app.engine().findObject(core::Names::intern(TEST_WALKER_SERVICE));
    }

    [[nodiscard]] const TestWalkerTable& walker() const {
        return *static_cast<const TestWalkerTable*>(walkerObject.table);
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-walker", .entry = &haylen_plugin_c_walker}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    std::uint64_t tree = 0;
    HaylenObject walkerObject{};
};

// The character of the plugin falls onto the ground, walks along it and stops at a wall, and it takes its body out of the world as its owner ends.
TEST_F(ContractCharacters2DTest, APluginWalksACharacterToAWallAndTakesItAway) {
    static_cast<void>(world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {40.0F, 400.0F}}), .position = {200.0F, 200.0F}}));
    const std::size_t bodies = world->getBodyCount();
    ASSERT_EQ(walker().spawn(walkerObject.self, tree, {0.0F, 200.0F}, 120.0F, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(world->getBodyCount(), bodies + 1);

    HaylenVec2 place{};
    bool grounded = false;
    run(60);
    ASSERT_EQ(walker().getPlace(walkerObject.self, &place, &grounded, nullptr), HAYLEN_RESULT_OK);
    EXPECT_TRUE(grounded);
    EXPECT_NEAR(place.y, 276.0F, 1.0F);
    EXPECT_NEAR(place.x, 120.0F, 2.0F);

    run(120);
    ASSERT_EQ(walker().getPlace(walkerObject.self, &place, &grounded, nullptr), HAYLEN_RESULT_OK);
    EXPECT_NEAR(place.x, 168.0F, 1.0F);

    walker().leave(walkerObject.self);
    EXPECT_EQ(world->getBodyCount(), bodies);
    EXPECT_EQ(walker().getPlace(walkerObject.self, &place, &grounded, nullptr), HAYLEN_RESULT_STALE);
}

// A character of the C++ code of the app is the same to a plugin: the list of its world, the search by its body and the object of the app name one handle, and the plugin moves it and takes it away.
TEST_F(ContractCharacters2DTest, APluginReachesTheCharacterOfTheApp) {
    const auto hero = std::make_shared<Character2D>(*world, Character2D::Options{.position = {0.0F, 200.0F}});
    const auto characters = app.engine().getClient<Characters2DClient>();
    const HaylenHandle asked = app.engine().getClient<Worlds2DClient>().getOfTree(tree);
    std::vector<HaylenHandle> found;
    // clang-format off
    const HaylenSink sink{.write = [](void* list, const void* item) { static_cast<std::vector<HaylenHandle>*>(list)->push_back(static_cast<const HaylenPhysics2DCharacters2DCharacterEntry*>(item)->character); }, .user = &found};
    // clang-format on
    characters.listCharacters(asked, sink);
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(characters.fromInstance({.type = app.engine().getTypes().get<Character2D>().getId(), .pointer = hero.get()}), found.front());
    EXPECT_EQ(characters.findOfBody(asked, hero->getBody().getId()), found.front());

    static_cast<void>(characters.move(found.front(), {30.0F, 0.0F}));
    EXPECT_NEAR(hero->getPosition().x, 30.0F, 0.1F);
    characters.release(found.front());
    EXPECT_FALSE(hero->isValid());
    EXPECT_EQ(world->getBodyCount(), 1U);
}

// A character goes with its world, so a plugin that still holds its handle gets a failure instead of the memory that the world left.
TEST_F(ContractCharacters2DTest, ACharacterGoesWithItsWorld) {
    const auto characters = app.engine().getClient<Characters2DClient>();
    const HaylenHandle asked = app.engine().getClient<Worlds2DClient>().getOfTree(tree);
    const HaylenHandle character = characters.create(asked, 0, {.position = {0.0F, 200.0F}, .radius = 12.0F, .height = 48.0F, .filter = {.category = 1, .mask = ~std::uint32_t{0}}});
    EXPECT_EQ(characters.getState(character).position, (math::Vec2{0.0F, 200.0F}));

    world->destroy();
    try {
        static_cast<void>(characters.getState(character));
        ADD_FAILURE() << "The character outlived its world.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_STALE);
    }
}

} // namespace haylen::physics2d
