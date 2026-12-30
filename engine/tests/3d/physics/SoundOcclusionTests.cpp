#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/SoundOcclusion3D.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// Voices of the mixer of an app behind the bodies of a world, which the occlusion hears through the rays it casts after every step and muffles through the client of the mixer.
class SoundOcclusion3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kRate = 48000;

    [[nodiscard]] audio::Mixer::VoiceId playAt(math::Vec3 position) {
        const audio::Sound tone = audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate);
        return mixer.play(tone, {.loop = true, .emitter = audio::Emitter{.position = position}});
    }

    static void run(PhysicsWorld3D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    test::EngineFixture fixture;
    audio::Mixer& mixer = fixture.engine().getService<audio::Audio>().getMixer();
    const audio::MixerClient client = fixture.engine().getClient<audio::MixerClient>();
    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
    PhysicsWorld3D world{{.gravity = {}}, backend};
};

TEST_F(SoundOcclusion3DTest, MufflesAVoiceThatAWallHidesFromTheListener) {
    const auto wall = backend->createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    Body3D slab = world.addBody({.type = Body3D::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});
    const audio::Mixer::VoiceId open = playAt({20.0F, 0.0F, 0.0F});

    SoundOcclusion3D occlusion(world, client, {.direct = 0.8F, .reverb = 0.4F, .smoothing = 0.0F});
    occlusion.addVoice(hidden);
    occlusion.addVoice(open);
    run(world, 1);
    EXPECT_FLOAT_EQ(occlusion.getBlocked(hidden), 1.0F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).direct, 0.8F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).reverb, 0.4F);
    EXPECT_EQ(occlusion.getBlocked(open), 0.0F);

    // A body that the occlusion ignores hides nothing.
    occlusion.setOptions({.direct = 0.8F, .reverb = 0.4F, .smoothing = 0.0F, .ignore = {slab}});
    run(world, 1);
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);

    // The occlusion still takes a change once a body that it ignores left.
    slab.remove();
    occlusion.setOptions({.direct = 0.5F, .ignore = {slab}});
    EXPECT_TRUE(occlusion.getOptions().ignore.empty());
}

TEST_F(SoundOcclusion3DTest, SmoothsTheChangeOverTime) {
    const auto wall = backend->createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    world.addBody({.type = Body3D::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});

    SoundOcclusion3D occlusion(world, client, {.smoothing = 0.5F});
    occlusion.addVoice(hidden);
    run(world, 1);
    const float first = occlusion.getBlocked(hidden);
    EXPECT_GT(first, 0.0F);
    EXPECT_LT(first, 0.1F);

    run(world, 120);
    EXPECT_GT(occlusion.getBlocked(hidden), 0.95F);
}

TEST_F(SoundOcclusion3DTest, LetsAVoiceGoWhenItEndsOrLeaves) {
    const auto wall = backend->createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    world.addBody({.type = Body3D::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});
    const audio::Mixer::VoiceId ending = playAt({0.0F, 1.0F, -4.0F});

    SoundOcclusion3D occlusion(world, client, {.smoothing = 0.0F});
    occlusion.addVoice(hidden);
    occlusion.addVoice(ending);
    run(world, 1);
    ASSERT_EQ(occlusion.size(), 2U);

    mixer.stop(ending);
    mixer.update(0.1F);
    ASSERT_FALSE(mixer.isActive(ending));
    run(world, 1);
    EXPECT_FALSE(occlusion.hasVoice(ending));

    occlusion.removeVoice(hidden);
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);

    occlusion.addVoice(hidden);
    run(world, 1);
    occlusion.remove();
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
    EXPECT_THROW(occlusion.addVoice(hidden), std::logic_error);
}

// A voice may play on after the scene whose wall hid it, and nothing hides it any more.
TEST_F(SoundOcclusion3DTest, OpensItsVoicesWhenTheWorldEnds) {
    const auto wall = backend->createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    world.addBody({.type = Body3D::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});
    SoundOcclusion3D occlusion(world, client, {.smoothing = 0.0F});
    occlusion.addVoice(hidden);
    run(world, 1);
    ASSERT_GT(mixer.getOcclusion(hidden).direct, 0.0F);

    world.destroy();
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
}

TEST_F(SoundOcclusion3DTest, RefusesVoicesOutsideTheWorldAndOptionsOutOfRange) {
    SoundOcclusion3D occlusion(world, client, {});
    const audio::Mixer::VoiceId flat = mixer.play(audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate), {.loop = true});
    EXPECT_THROW(occlusion.addVoice(flat), std::invalid_argument);
    EXPECT_THROW(occlusion.setOptions({.direct = 2.0F}), std::invalid_argument);
    EXPECT_THROW(occlusion.setOptions({.spread = -1.0F}), std::invalid_argument);
    EXPECT_THROW(SoundOcclusion3D(world, client, {.smoothing = -1.0F}), std::invalid_argument);
}

} // namespace haylen::physics3d
