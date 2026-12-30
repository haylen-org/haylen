#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "ShelterPlugin.h"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ForceFields2DClient.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// A plugin of C adds force fields and occlusions of sounds to the 2D world of the app through `haylen.physics2d.ForceFields2D` and `haylen.physics2d.SoundOcclusions2D`.
class ContractForceFields2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kRate = 48000;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = app.engine().getService<Physics2DPlugin>().getWorld(*nodesWorld);
        world->setGravity({});
        tree = nodesWorld->getTree<nodes2d::NodeTree2D>()->getKey();
        object = app.engine().findObject(core::Names::intern(TEST_SHELTER_SERVICE));
    }

    [[nodiscard]] const TestShelterTable& shelter() const {
        return *static_cast<const TestShelterTable*>(object.table);
    }

    [[nodiscard]] Body2D addBall(math::Vec2 position) {
        return world->addBody({.type = Body2D::Type::Dynamic, .shape = CollisionShape2D::make(CollisionShape2D::Circle{.radius = 5.0F}), .position = position});
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-shelter", .entry = &haylen_plugin_c_shelter}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    std::uint64_t tree = 0;
    HaylenObject object{};
};

// The wind of the plugin leaves alone what rides in the hold of a boat that sails, reaches it once the plugin takes the hold away, and blows no more once the owner of the plugin ended.
TEST_F(ContractForceFields2DTest, APluginLeavesTheHoldOfABoatOutOfItsWind) {
    const Body2D boat = world->addBody({.type = Body2D::Type::Kinematic, .shape = CollisionShape2D::make(CollisionShape2D::Box{{10.0F, 10.0F}}), .position = {0.0F, 100.0F}});
    const Body2D dry = addBall({100.0F, 100.0F});
    const Body2D open = addBall({100.0F, 400.0F});
    ASSERT_EQ(shelter().blow(object.self, tree, boat.getId(), nullptr), HAYLEN_RESULT_OK);
    run(30);
    EXPECT_FLOAT_EQ(dry.getPosition().y, 100.0F);
    EXPECT_LT(open.getPosition().y, 380.0F);
    EXPECT_EQ(shelter().countBodies(object.self), 1U);

    ASSERT_EQ(shelter().open(object.self, nullptr), HAYLEN_RESULT_OK);
    run(30);
    EXPECT_LT(dry.getPosition().y, 80.0F);
    EXPECT_EQ(shelter().countBodies(object.self), 2U);

    shelter().leave(object.self);
    EXPECT_EQ(shelter().open(object.self, nullptr), HAYLEN_RESULT_STALE);
    const float speed = open.getLinearVelocity().y;
    run(10);
    EXPECT_FLOAT_EQ(open.getLinearVelocity().y, speed);
}

// A field needs an area, an exclusion a size and a live body of its world, and a field that ended with its world fails.
TEST_F(ContractForceFields2DTest, RefusesAFieldWithoutAnAreaAndOneThatEnded) {
    const auto fields = app.engine().getClient<ForceFields2DClient>();
    const HaylenHandle asked = app.engine().getClient<Worlds2DClient>().getOfTree(tree);
    // clang-format off
    const auto resultOf = [](const auto& call) -> HaylenResult {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    };
    // clang-format on

    ForceFields2DClient::Options options = fields.getDefaultOptions();
    EXPECT_EQ(resultOf([&] { fields.add(asked, 0, options); }), HAYLEN_RESULT_INVALID);
    options.radius = 100.0F;
    const HaylenPhysics2DForceFields2DExclusion flat = ForceFields2DClient::Exclusion::toC({.position = {1.0F, 2.0F}});
    options.exclusions = {&flat, 1};
    EXPECT_EQ(resultOf([&] { fields.add(asked, 0, options); }), HAYLEN_RESULT_INVALID);
    options.exclusions = {};
    const HaylenHandle field = fields.add(asked, 0, options);
    EXPECT_EQ(fields.getState(field).bounds, (math::Rect2D{-100.0F, -100.0F, 200.0F, 200.0F}));

    world->destroy();
    EXPECT_EQ(resultOf([&] { static_cast<void>(fields.getState(field)); }), HAYLEN_RESULT_STALE);
}

// The plugin muffles a voice of the app that a wall hides from the listener, and lets it sound again once its owner ends.
TEST_F(ContractForceFields2DTest, APluginMufflesTheVoiceBehindAWall) {
    audio::Mixer& mixer = app.engine().getService<audio::Audio>().getMixer();
    static_cast<void>(world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 400.0F}}), .position = {200.0F, 0.0F}}));
    const audio::Mixer::VoiceId hidden = mixer.play(audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate), {.loop = true, .emitter = audio::Emitter{.space = audio::SpatializerClient::Space::Plane, .position = {400.0F, 0.0F, 0.0F}}});
    ASSERT_EQ(shelter().muffle(object.self, tree, hidden, nullptr), HAYLEN_RESULT_OK);
    run(1);

    float share = 0.0F;
    ASSERT_EQ(shelter().getBlocked(object.self, &share, nullptr), HAYLEN_RESULT_OK);
    EXPECT_FLOAT_EQ(share, 1.0F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).direct, 0.8F);

    shelter().leave(object.self);
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
    EXPECT_EQ(shelter().getBlocked(object.self, &share, nullptr), HAYLEN_RESULT_STALE);
}

} // namespace haylen::physics2d
