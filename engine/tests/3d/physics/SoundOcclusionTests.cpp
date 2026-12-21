#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend.hpp"
#include "haylen/3d/physics/SoundOcclusion3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::physics3d {

// Voices of a mixer without a device behind the bodies of a world, which the occlusion hears through the rays it casts after every step.
class SoundOcclusion3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr std::uint32_t kRate = 48000;

    void TearDown() override {
        jobs.stop();
    }

    [[nodiscard]] audio::Mixer::VoiceId playAt(math::Vec3 position) {
        const audio::Sound tone = audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate);
        return mixer.play(tone, {.loop = true, .emitter = audio::Emitter{.position = position}});
    }

    static void run(World& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    jolt::Backend backend;
    World world{{.gravity = {}}, backend};
    core::JobSystem jobs{[](const std::string& message) { ADD_FAILURE() << message; }};
    audio::Mixer mixer{{.device = false, .sampleRate = kRate}, jobs};
};

TEST_F(SoundOcclusion3DTest, MufflesAVoiceThatAWallHidesFromTheListener) {
    const auto wall = backend.createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    const Body slab = world.addBody({.type = Body::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});
    const audio::Mixer::VoiceId open = playAt({20.0F, 0.0F, 0.0F});

    SoundOcclusion3D occlusion(world, mixer, {.direct = 0.8F, .reverb = 0.4F, .smoothing = 0.0F});
    occlusion.add(hidden);
    occlusion.add(open);
    run(world, 1);
    EXPECT_FLOAT_EQ(occlusion.getBlocked(hidden), 1.0F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).direct, 0.8F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).reverb, 0.4F);
    EXPECT_EQ(occlusion.getBlocked(open), 0.0F);

    // A body that the occlusion ignores hides nothing.
    occlusion.setOptions({.direct = 0.8F, .reverb = 0.4F, .smoothing = 0.0F, .ignore = {slab}});
    run(world, 1);
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
}

TEST_F(SoundOcclusion3DTest, SmoothsTheChangeOverTime) {
    const auto wall = backend.createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    world.addBody({.type = Body::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});

    SoundOcclusion3D occlusion(world, mixer, {.smoothing = 0.5F});
    occlusion.add(hidden);
    run(world, 1);
    const float first = occlusion.getBlocked(hidden);
    EXPECT_GT(first, 0.0F);
    EXPECT_LT(first, 0.1F);

    run(world, 120);
    EXPECT_GT(occlusion.getBlocked(hidden), 0.95F);
}

TEST_F(SoundOcclusion3DTest, LetsAVoiceGoWhenItEndsOrLeaves) {
    const auto wall = backend.createShape({.geometry = CollisionShape3D::Box{.size = {6.0F, 6.0F, 0.2F}}});
    world.addBody({.type = Body::Type::Static, .shape = wall, .position = {0.0F, 0.0F, -2.0F}});
    const audio::Mixer::VoiceId hidden = playAt({0.0F, 0.0F, -4.0F});
    const audio::Mixer::VoiceId ending = playAt({0.0F, 1.0F, -4.0F});

    SoundOcclusion3D occlusion(world, mixer, {.smoothing = 0.0F});
    occlusion.add(hidden);
    occlusion.add(ending);
    run(world, 1);
    ASSERT_EQ(occlusion.size(), 2U);

    mixer.stop(ending);
    std::vector<float> block(kRate / 10 * mixer.getChannels());
    mixer.render(block);
    mixer.update(0.0F);
    ASSERT_FALSE(mixer.isActive(ending));
    run(world, 1);
    EXPECT_FALSE(occlusion.has(ending));

    occlusion.remove(hidden);
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);

    occlusion.add(hidden);
    run(world, 1);
    occlusion.destroy();
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
    EXPECT_THROW(occlusion.add(hidden), std::logic_error);
}

TEST_F(SoundOcclusion3DTest, RefusesVoicesOutsideTheWorldAndOptionsOutOfRange) {
    SoundOcclusion3D occlusion(world, mixer, {});
    const audio::Mixer::VoiceId flat = mixer.play(audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate), {.loop = true});
    EXPECT_THROW(occlusion.add(flat), std::invalid_argument);
    EXPECT_THROW(occlusion.setOptions({.direct = 2.0F}), std::invalid_argument);
    EXPECT_THROW(occlusion.setOptions({.spread = -1.0F}), std::invalid_argument);
    EXPECT_THROW(SoundOcclusion3D(world, mixer, {.smoothing = -1.0F}), std::invalid_argument);
}

} // namespace haylen::physics3d
