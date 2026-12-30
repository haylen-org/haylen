#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/SoundOcclusion2D.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// A sound behind a wall is muffled for a listener in the plane, one beside the edge of the wall in part, and one in the open or in the world of a 3D scene is not.
class SoundOcclusion2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] audio::Mixer::VoiceId playAt(audio::SpatializerClient::Space space, math::Vec3 position) {
        const audio::Sound tone = audio::Sound::fromSamples(std::vector<float>(kRate, 0.5F), 1, kRate);
        return mixer.play(tone, {.loop = true, .emitter = audio::Emitter{.space = space, .position = position}});
    }

    static constexpr std::uint32_t kRate = 48000;

    test::EngineFixture fixture;
    audio::Mixer& mixer = fixture.engine().getService<audio::Audio>().getMixer();
    const audio::MixerClient client = fixture.engine().getClient<audio::MixerClient>();
    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{.gravity = {}}, backend};
};

TEST_F(SoundOcclusion2DTest, MufflesAVoiceByTheShareOfItThatAWallHides) {
    using Space = audio::SpatializerClient::Space;
    static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{20.0F, 200.0F}}), .position = {200.0F, 0.0F}}));
    const audio::Mixer::VoiceId hidden = playAt(Space::Plane, {400.0F, 0.0F, 0.0F});
    const audio::Mixer::VoiceId grazed = playAt(Space::Plane, {205.0F, 115.0F, 0.0F});
    const audio::Mixer::VoiceId open = playAt(Space::Plane, {-400.0F, 0.0F, 0.0F});

    SoundOcclusion2D occlusion(world, client, {.direct = 0.8F, .reverb = 0.4F, .spread = 40.0F, .smoothing = 0.0F});
    for (const audio::Mixer::VoiceId voice : {hidden, grazed, open}) {
        occlusion.addVoice(voice);
    }

    world.step(1.0F / 60.0F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).direct, 0.8F);
    EXPECT_FLOAT_EQ(mixer.getOcclusion(hidden).reverb, 0.4F);
    EXPECT_GT(occlusion.getBlocked(grazed), 0.1F);
    EXPECT_LT(occlusion.getBlocked(grazed), 0.9F);
    EXPECT_EQ(occlusion.getBlocked(open), 0.0F);

    EXPECT_THROW(occlusion.addVoice(playAt(Space::World, {0.0F, 0.0F, -4.0F})), std::invalid_argument);
    occlusion.remove();
    EXPECT_EQ(mixer.getOcclusion(hidden).direct, 0.0F);
}

} // namespace haylen::physics2d
