#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "ShelterPlugin.h"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Names.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// A plugin of C adds force fields and occlusions of sounds to the 3D world of the app through `haylen.physics3d.ForceFields3D` and `haylen.physics3d.SoundOcclusions3D`.
class ContractForceFields3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kRate = 48000;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = app.engine().getService<Physics3DPlugin>().getWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>()->getKey();
        object = app.engine().findObject(core::Names::intern(TEST_SHELTER_SERVICE));
    }

    [[nodiscard]] const TestShelterTable& shelter() const {
        return *static_cast<const TestShelterTable*>(object.table);
    }

    // A block of wood, which floats in water.
    [[nodiscard]] Body3D addBlock(math::Vec3 position) {
        return world->addBody({.type = Body3D::Type::Dynamic, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {0.5F, 0.5F, 0.5F}}, .density = 400.0F}), .position = position});
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-shelter", .entry = &haylen_plugin_c_shelter}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld3D> world;
    std::uint64_t tree = 0;
    HaylenObject object{};
};

// The water of the plugin floats a block in the sea and lets the one in the hold of a hull fall, until the plugin takes the hold away.
TEST_F(ContractForceFields3DTest, APluginKeepsItsWaterOutOfTheHoldOfAHull) {
    const Body3D hull = world->addBody({.type = Body3D::Type::Kinematic, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {0.1F, 0.1F, 0.1F}}}), .position = {0.0F, 6.0F, 0.0F}});
    const Body3D dry = addBlock({1.0F, 6.5F, 0.0F});
    const Body3D wet = addBlock({20.0F, 6.5F, 0.0F});
    ASSERT_EQ(shelter().flood(object.self, tree, hull.getId(), nullptr), HAYLEN_RESULT_OK);
    run(20);
    EXPECT_LT(dry.getPosition().y, 6.2F);
    EXPECT_GT(wet.getPosition().y, 6.5F);

    ASSERT_EQ(shelter().open(object.self, nullptr), HAYLEN_RESULT_OK);
    run(60);
    EXPECT_GT(dry.getPosition().y, 6.2F);
    shelter().leave(object.self);
    EXPECT_EQ(shelter().open(object.self, nullptr), HAYLEN_RESULT_STALE);
}

TEST_F(ContractForceFields3DTest, APluginMufflesTheVoiceBehindAWall) {
    audio::Mixer& mixer = app.engine().getService<audio::Audio>().getMixer();
    static_cast<void>(world->addBody({.type = Body3D::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}}), .position = {0.0F, 0.0F, -2.0F}}));
    const audio::Mixer::VoiceId hidden = mixer.play(audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate), {.loop = true, .emitter = audio::Emitter{.position = {0.0F, 0.0F, -4.0F}}});
    ASSERT_EQ(shelter().muffle3D(object.self, tree, hidden, nullptr), HAYLEN_RESULT_OK);
    run(1);

    float share = 0.0F;
    ASSERT_EQ(shelter().getBlocked(object.self, &share, nullptr), HAYLEN_RESULT_OK);
    EXPECT_FLOAT_EQ(share, 1.0F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).direct, 0.8F);

    shelter().leave(object.self);
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
}

} // namespace haylen::physics3d
