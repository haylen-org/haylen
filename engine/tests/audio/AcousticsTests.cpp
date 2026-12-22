#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/EarlyReflections.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::audio {

// Occlusion, sends, the bus of a voice, the zones of a space and early reflections, heard through a mixer without a device.
class AcousticsTest : public MixerFixture {
  protected:
    void SetUp() override {
        mixer.setSpatialization(Emitter::Space::World, {.minDistance = 100.0F, .maxDistance = 200.0F});
        rooms = mixer.createBus("rooms");
        hall = mixer.createBus("hall");
    }

    // Plays a looping tone at the place in the world on the bus of the rooms, which the tests silence so only what reaches the hall sounds.
    Mixer::VoiceId playAt(math::Vec3 position) {
        return mixer.play(makeTone(toFrames(1.0F)), {.bus = rooms, .loop = true, .emitter = Emitter{.position = position}});
    }

    float listen() {
        mixer.update(1.0F / 60.0F);
        return settledPeak(256);
    }

    Mixer::BusId rooms{};
    Mixer::BusId hall{};
};

TEST_F(AcousticsTest, OcclusionLowersWhatTheListenerHearsStraightFromAVoice) {
    const Mixer::VoiceId voice = playAt({0.0F, 0.0F, -1.0F});
    const float open = listen();
    ASSERT_GT(open, 0.1F);

    mixer.setOcclusion(voice, {.direct = 0.5F});
    EXPECT_EQ(mixer.getOcclusion(voice).direct, 0.5F);
    EXPECT_NEAR(listen(), open * 0.5F, 0.02F);

    mixer.setOcclusion(voice, {.direct = 1.0F});
    EXPECT_LT(listen(), 0.001F);

    mixer.setOcclusion(voice, {});
    EXPECT_NEAR(listen(), open, 0.02F);

    const Mixer::VoiceId flat = mixer.play(makeTone(toFrames(1.0F)), {.loop = true});
    EXPECT_THROW(mixer.setOcclusion(flat, {.direct = 0.5F}), std::invalid_argument);
    EXPECT_THROW(mixer.setOcclusion(voice, {.direct = 1.5F}), std::invalid_argument);
}

TEST_F(AcousticsTest, SendsAVoiceToAnotherBusBesidesItsOwn) {
    const Mixer::VoiceId voice = playAt({0.0F, 0.0F, -1.0F});
    const float open = listen();
    mixer.setBusVolume(rooms, 0.0F);
    EXPECT_LT(listen(), 0.001F);

    mixer.setSend(voice, hall, 0.5F);
    EXPECT_EQ(mixer.getSend(voice, hall), 0.5F);
    EXPECT_NEAR(listen(), open * 0.5F, 0.02F);

    mixer.setOcclusion(voice, {.reverb = 1.0F});
    EXPECT_LT(listen(), 0.001F);
    mixer.setOcclusion(voice, {});

    mixer.setSend(voice, hall, 0.0F);
    EXPECT_EQ(mixer.getSend(voice, hall), 0.0F);
    EXPECT_LT(listen(), 0.001F);

    EXPECT_THROW(mixer.setSend(voice, rooms, 0.5F), std::invalid_argument);
    EXPECT_THROW(mixer.setSend(voice, hall, 2.0F), std::invalid_argument);
}

TEST_F(AcousticsTest, MovesAVoiceToAnotherBus) {
    const Mixer::VoiceId voice = playAt({0.0F, 0.0F, -1.0F});
    mixer.setBusVolume(rooms, 0.0F);
    EXPECT_EQ(mixer.getVoiceBus(voice), rooms);
    EXPECT_LT(listen(), 0.001F);

    mixer.setVoiceBus(voice, hall);
    EXPECT_EQ(mixer.getVoiceBus(voice), hall);
    EXPECT_GT(listen(), 0.1F);

    mixer.stop(voice);
    static_cast<void>(listen());
    mixer.update(0.0F);
    ASSERT_FALSE(mixer.isActive(voice));
    EXPECT_FALSE(mixer.getVoiceBus(voice));
}

TEST_F(AcousticsTest, ZonesRouteAndSendTheVoicesInsideThem) {
    const Mixer::VoiceId voice = playAt({0.0F, 0.0F, -1.0F});
    const float open = listen();
    mixer.setBusVolume(rooms, 0.0F);

    const Mixer::ZoneId cave = mixer.addZone({.shape = Mixer::Zone::Shape::Sphere, .center = {0.0F, 0.0F, -1.0F}, .radius = 2.0F, .bus = hall});
    EXPECT_NEAR(listen(), open, 0.02F);
    EXPECT_EQ(mixer.getVoiceBus(voice), hall);

    mixer.setPosition(voice, math::Vec3{0.0F, 0.0F, -10.0F});
    EXPECT_LT(listen(), 0.001F);
    EXPECT_EQ(mixer.getVoiceBus(voice), rooms);

    mixer.setZone(cave, {.shape = Mixer::Zone::Shape::Sphere, .center = {0.0F, 0.0F, -10.0F}, .radius = 2.0F, .reverbBus = hall, .send = 0.5F});
    EXPECT_GT(listen(), 0.0F);
    EXPECT_EQ(mixer.getVoiceBus(voice), rooms);

    mixer.removeZone(cave);
    EXPECT_FALSE(mixer.getZone(cave));
    EXPECT_LT(listen(), 0.001F);

    EXPECT_THROW(static_cast<void>(mixer.addZone({.center = {0.0F, 0.0F, 0.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.addZone({.shape = Mixer::Zone::Shape::Sphere, .radius = 0.0F, .bus = hall})), std::invalid_argument);
}

TEST_F(AcousticsTest, TheZoneOfTheHighestPriorityWins) {
    const Mixer::VoiceId voice = playAt({0.0F, 0.0F, -1.0F});
    const Mixer::BusId cellar = mixer.createBus("cellar");
    static_cast<void>(mixer.addZone({.halfExtents = {5.0F, 5.0F, 5.0F}, .bus = hall, .priority = 1}));
    static_cast<void>(mixer.addZone({.halfExtents = {5.0F, 5.0F, 5.0F}, .bus = cellar}));
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceBus(voice), hall);
}

TEST_F(AcousticsTest, MeasuresTheDepthOfAPointInsideAZone) {
    const Mixer::Zone sphere{.shape = Mixer::Zone::Shape::Sphere, .center = {1.0F, 0.0F, 0.0F}, .radius = 2.0F};
    EXPECT_NEAR(sphere.getDepth({2.0F, 0.0F, 0.0F}), 1.0F, 1e-5F);
    EXPECT_NEAR(sphere.getDepth({4.0F, 0.0F, 0.0F}), -1.0F, 1e-5F);

    // A box turned a quarter around the vertical axis lays its long side along the depth of the world.
    Mixer::Zone box{.halfExtents = {2.0F, 1.0F, 0.5F}};
    EXPECT_NEAR(box.getDepth({0.0F, 0.0F, 1.5F}), -1.0F, 1e-5F);
    box.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), std::numbers::pi_v<float> / 2.0F);
    EXPECT_NEAR(box.getDepth({0.0F, 0.0F, 1.5F}), 0.5F, 1e-5F);
}

TEST_F(AcousticsTest, EarlyReflectionsEchoAnImpulseWithinTheTimeOfTheRoom) {
    auto reflections = std::make_shared<EarlyReflections>(EarlyReflections::Settings{.roomSize = 10.0F, .wet = 1.0F, .dry = 0.0F});
    const float tail = reflections->getTail();
    EXPECT_GT(tail, 20.0F / 343.0F);

    mixer.addBusEffect(Mixer::kMaster, reflections);
    static_cast<void>(mixer.play(makeImpulse(toFrames(0.2F))));
    const std::vector<float> left = renderLeft(toFrames(0.2F));

    // The first frames hold no dry sound, and every echo arrives before the tail ends.
    const auto loudest = std::ranges::max_element(left, {}, [](float sample) { return std::abs(sample); });
    const auto echo = static_cast<std::size_t>(loudest - left.begin());
    EXPECT_GT(std::abs(*loudest), 0.05F);
    EXPECT_GT(echo, toFrames(0.005F));
    EXPECT_LT(echo, toFrames(tail) + 2048);

    EXPECT_THROW(reflections->setRoomSize(0.5F), std::invalid_argument);
    EXPECT_THROW(EarlyReflections(EarlyReflections::Settings{.wet = -1.0F}), std::invalid_argument);
}

} // namespace haylen::audio
