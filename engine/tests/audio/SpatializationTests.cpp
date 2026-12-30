#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/PanSpatializer.hpp"
#include "haylen/audio/Spatialization.hpp"
#include "haylen/audio/Spatializer.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

class SpatializationTest : public MixerFixture {
  protected:
    // A spatializer that a plugin could give, which plays every voice at half its volume on the left only.
    class LeftSpatializer final : public Spatializer {
      public:
        [[nodiscard]] Mix spatialize(const Listener&, const Emitter&, math::Vec3, const Spatialization&) override {
            return {.gain = 0.5F, .pan = -1.0F};
        }
    };

    // Returns an emitter in the world at the angle in radians from the front of a listener at the origin that faces `-z`, positive to its right.
    [[nodiscard]] static Emitter around(float angle, float distance) {
        return {.position = {std::sin(angle) * distance, 0.0F, -std::cos(angle) * distance}};
    }

    // Mixes a settled block and returns the loudest sample of the left and of the right channel.
    [[nodiscard]] std::array<float, 2> settledEars(std::size_t count) {
        peak(2048);
        std::vector<float> samples(count * 2);
        mixer.render(samples);
        std::array<float, 2> loudest{};
        for (std::size_t frame = 0; frame < count; ++frame) {
            loudest[0] = std::max(loudest[0], std::abs(samples[frame * 2]));
            loudest[1] = std::max(loudest[1], std::abs(samples[frame * 2 + 1]));
        }

        return loudest;
    }

    PanSpatializer spatializer;
};

TEST_F(SpatializationTest, AttenuationModelsFollowOpenAL) {
    using Model = Spatialization::Model;

    Spatialization linear{.minDistance = 100.0F, .maxDistance = 1100.0F};
    EXPECT_EQ(linear.getGain(50.0F), 1.0F);
    EXPECT_EQ(linear.getGain(100.0F), 1.0F);
    EXPECT_NEAR(linear.getGain(600.0F), 0.5F, 1e-6F);
    EXPECT_EQ(linear.getGain(1100.0F), 0.0F);
    EXPECT_EQ(linear.getGain(5000.0F), 0.0F);
    linear.rolloff = 0.5F;
    EXPECT_NEAR(linear.getGain(1100.0F), 0.5F, 1e-6F);
    linear.rolloff = 2.0F;
    EXPECT_EQ(linear.getGain(800.0F), 0.0F);

    // Inverse and exponential fade more slowly and stop fading at the maximum distance.
    const Spatialization inverse{.model = Model::Inverse, .minDistance = 100.0F, .maxDistance = 1100.0F};
    EXPECT_EQ(inverse.getGain(50.0F), 1.0F);
    EXPECT_NEAR(inverse.getGain(200.0F), 0.5F, 1e-6F);
    EXPECT_NEAR(inverse.getGain(400.0F), 0.25F, 1e-6F);
    EXPECT_NEAR(inverse.getGain(5000.0F), 100.0F / 1100.0F, 1e-6F);

    const Spatialization exponential{.model = Model::Exponential, .minDistance = 100.0F, .maxDistance = 1100.0F, .rolloff = 2.0F};
    EXPECT_NEAR(exponential.getGain(200.0F), 0.25F, 1e-6F);
    EXPECT_NEAR(exponential.getGain(5000.0F), 1.0F / 121.0F, 1e-6F);
}

// A voice on the plane pans by its offset along the right of the listener, which is `+x` for a listener of a 2D scene and `+z` for one that faces `+x`.
TEST_F(SpatializationTest, PlaneVoicesPanByTheOffsetAlongTheRightOfTheListener) {
    const Spatialization settings{.panDistance = 500.0F};
    const Listener listener{};
    EXPECT_EQ(spatializer.spatialize(listener, Emitter::onPlane({250.0F, 999.0F}), {}, settings).pan, 0.5F);
    EXPECT_EQ(spatializer.spatialize(listener, Emitter::onPlane({-1000.0F, 0.0F}), {}, settings).pan, -1.0F);
    EXPECT_EQ(spatializer.spatialize(listener, Emitter::onPlane({0.0F, -300.0F}), {}, settings).pan, 0.0F);

    const Listener turned{.forward = math::Vec3::right()};
    EXPECT_EQ(spatializer.spatialize(turned, {.space = Emitter::Space::Plane, .position = {0.0F, 0.0F, 250.0F}}, {}, settings).pan, 0.5F);
}

// The defaults of the plane give a 2D scene the sound it always had: the linear fade from 100 to 1500 units, the pan over 1500 units and no Doppler effect.
TEST_F(SpatializationTest, TheDefaultsOfThePlaneKeepTheSoundOf2DScenes) {
    const Spatialization plane = mixer.getSpatialization(Emitter::Space::Plane);
    EXPECT_EQ(plane.model, Spatialization::Model::Linear);
    EXPECT_EQ(plane.minDistance, 100.0F);
    EXPECT_EQ(plane.maxDistance, 1500.0F);
    EXPECT_EQ(plane.panDistance, 1500.0F);
    EXPECT_EQ(plane.doppler, 0.0F);
    EXPECT_EQ(plane.speedOfSound, 3430.0F);

    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter::onPlane({300.0F, 400.0F})});
    mixer.setPosition(voice, math::Vec2{330.0F, 440.0F});
    mixer.update(0.1F);
    const std::optional<Spatializer::Mix> mix = mixer.getSpatialMix(voice);
    ASSERT_TRUE(mix.has_value());
    EXPECT_NEAR(mix->gain, 1.0F - (550.0F - 100.0F) / 1400.0F, 1e-6F);
    EXPECT_NEAR(mix->pan, 330.0F / 1500.0F, 1e-6F);
    EXPECT_EQ(mix->pitch, 1.0F);

    const std::optional<Emitter> emitter = mixer.getEmitter(voice);
    ASSERT_TRUE(emitter.has_value());
    EXPECT_EQ(emitter->space, Emitter::Space::Plane);
}

TEST_F(SpatializationTest, DopplerShiftsThePitchOfApproachingVoices) {
    Spatialization settings{.doppler = 1.0F, .speedOfSound = 340.0F};
    const math::Vec3 right{100.0F, 0.0F, 0.0F};
    EXPECT_NEAR(settings.getDopplerPitch(right, {}, {-34.0F, 0.0F, 0.0F}), 340.0F / 306.0F, 1e-5F);
    EXPECT_NEAR(settings.getDopplerPitch(right, {}, {34.0F, 0.0F, 0.0F}), 340.0F / 374.0F, 1e-5F);
    EXPECT_NEAR(settings.getDopplerPitch(right, {34.0F, 0.0F, 0.0F}, {}), 374.0F / 340.0F, 1e-5F);
    EXPECT_EQ(settings.getDopplerPitch(right, {}, {0.0F, 50.0F, 0.0F}), 1.0F);
    EXPECT_EQ(settings.getDopplerPitch({}, {}, {-34.0F, 0.0F, 0.0F}), 1.0F);
    EXPECT_EQ(settings.getDopplerPitch(right, {}, {-1000.0F, 0.0F, 0.0F}), Spatialization::kMaxDopplerPitch);
    EXPECT_EQ(settings.getDopplerPitch(right, {-1000.0F, 0.0F, 0.0F}, {}), Spatialization::kMinDopplerPitch);
    settings.doppler = 0.0F;
    EXPECT_EQ(settings.getDopplerPitch(right, {}, {-34.0F, 0.0F, 0.0F}), 1.0F);
}

TEST_F(SpatializationTest, MovingVoicesPlayFasterAsTheyApproach) {
    mixer.setSpatialization(Emitter::Space::Plane, {.maxDistance = 2000.0F, .doppler = 1.0F, .speedOfSound = 1000.0F});
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(4.0F)), {.emitter = Emitter::onPlane({500.0F, 0.0F})});
    mixer.setPosition(voice, math::Vec2{480.0F, 0.0F});
    mixer.update(0.1F);

    double start = mixer.getTime(voice);
    peak(toFrames(0.5F));
    EXPECT_NEAR(mixer.getTime(voice) - start, 0.625F, 0.02F);
    EXPECT_EQ(mixer.getPitch(voice), 1.0F);

    mixer.update(0.1F);
    start = mixer.getTime(voice);
    peak(toFrames(0.5F));
    EXPECT_NEAR(mixer.getTime(voice) - start, 0.5F, 0.02F);
}

// The listener hears from where the app places it, and the Doppler effect reads the velocity the app gives it.
TEST_F(SpatializationTest, TheListenerHearsFromItsPlaceAndMovesAtItsVelocity) {
    mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter::onPlane({3000.0F, 40.0F})});
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(settledPeak(256), 0.0F);

    mixer.setListener({.position = {3000.0F, 40.0F, 0.0F}});
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getListener().position, (math::Vec3{3000.0F, 40.0F, 0.0F}));
    EXPECT_NEAR(settledPeak(256), 0.5F, 0.01F);

    mixer.setSpatialization(Emitter::Space::Plane, {.maxDistance = 2000.0F, .doppler = 1.0F, .speedOfSound = 1000.0F});
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(4.0F)), {.emitter = Emitter::onPlane({3500.0F, 40.0F})});
    mixer.setListener({.position = {3000.0F, 40.0F, 0.0F}, .velocity = {250.0F, 0.0F, 0.0F}});
    mixer.update(0.1F);
    const double start = mixer.getTime(voice);
    peak(toFrames(0.5F));
    EXPECT_NEAR(mixer.getTime(voice) - start, 0.625F, 0.02F);
}

// The ear away from a voice at the side hears it 9 decibels quieter where the output may be headphones, in both spaces, while speakers and the pan of the app itself leave that side silent.
TEST_F(SpatializationTest, TheFarEarHearsAVoiceAtTheSideUnlessSpeakersPlayIt) {
    mixer.setSpatialization(Emitter::Space::Plane, {.maxDistance = 2000.0F, .panDistance = 400.0F});
    for (const Emitter& side : {Emitter{.position = {2.0F, 0.0F, 0.0F}}, Emitter::onPlane({800.0F, 0.0F})}) {
        mixer.stopAll();
        mixer.setHeadphones(Mixer::Headphones::Unknown);
        const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = side});
        const std::array<float, 2> ears = settledEars(256);
        ASSERT_GT(ears[1], 0.05F);
        EXPECT_NEAR(20.0F * std::log10(ears[0] / ears[1]), -9.1F, 0.1F);
        const std::optional<Spatializer::Mix> mix = mixer.getSpatialMix(voice);
        ASSERT_TRUE(mix.has_value());
        EXPECT_NEAR(mix->pan, 1.0F, 1e-6F);
        EXPECT_NEAR(mix->getLeftGain(), mix->getRightGain() * Mixer::kFarEarGain, 1e-6F);

        mixer.setHeadphones(Mixer::Headphones::Disconnected);
        EXPECT_NEAR(settledEars(256)[0], 0.0F, 1e-4F);
    }

    mixer.stopAll();
    mixer.setHeadphones(Mixer::Headphones::Unknown);
    mixer.play(makeTone(toFrames(1.0F)), {.pan = 1.0F, .loop = true});
    EXPECT_NEAR(settledEars(256)[0], 0.0F, 1e-4F);
}

// A voice of the world to the right of the listener sounds in the right speaker only, and one to its left in the left one, at the gain of its distance.
TEST_F(SpatializationTest, EachSpeakerPlaysTheVoicesOnItsSide) {
    mixer.setHeadphones(Mixer::Headphones::Disconnected);
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter{.position = {2.0F, 0.0F, 0.0F}}});
    std::array<float, 2> ears = settledEars(256);
    EXPECT_NEAR(ears[0], 0.0F, 1e-4F);
    EXPECT_NEAR(ears[1], 0.25F, 0.01F);

    mixer.setPosition(voice, math::Vec3{-2.0F, 0.0F, 0.0F});
    ears = settledEars(256);
    EXPECT_NEAR(ears[0], 0.25F, 0.01F);
    EXPECT_NEAR(ears[1], 0.0F, 1e-4F);

    mixer.setPosition(voice, math::Vec3{0.0F, 0.0F, -2.0F});
    ears = settledEars(256);
    EXPECT_NEAR(ears[0], 0.25F, 0.01F);
    EXPECT_NEAR(ears[1], 0.25F, 0.01F);

    // A listener that turns to face `+x` has the voice in front of it on its left at once, before the next update, as a listener that follows the predicted head of XR needs.
    mixer.setListener({.forward = math::Vec3::right()});
    ears = settledEars(256);
    EXPECT_NEAR(ears[0], 0.25F, 0.01F);
    EXPECT_NEAR(ears[1], 0.0F, 1e-4F);
}

// The azimuth of a voice of the world gives the pan, the sine of its angle from the front, which the balance turns into the gains of the ears, and a voice within the pan distance moves toward the center.
TEST_F(SpatializationTest, TheAzimuthGivesTheGainsOfTheEars) {
    const Spatialization settings = Spatialization::getDefault(Emitter::Space::World);
    const Listener listener{};
    const float gain = settings.getGain(2.0F);

    const Spatializer::Mix front = spatializer.spatialize(listener, around(0.0F, 2.0F), {}, settings);
    EXPECT_NEAR(front.pan, 0.0F, 1e-6F);
    EXPECT_NEAR(front.getLeftGain(), gain, 1e-6F);
    EXPECT_NEAR(front.getRightGain(), gain, 1e-6F);

    const Spatializer::Mix right = spatializer.spatialize(listener, around(math::Math::kHalfPi, 2.0F), {}, settings);
    EXPECT_NEAR(right.pan, 1.0F, 1e-6F);
    EXPECT_NEAR(right.getLeftGain(), 0.0F, 1e-6F);
    EXPECT_NEAR(right.getRightGain(), gain, 1e-6F);

    const Spatializer::Mix aside = spatializer.spatialize(listener, around(math::Math::radians(-30.0F), 2.0F), {}, settings);
    EXPECT_NEAR(aside.pan, -0.5F, 1e-5F);
    EXPECT_NEAR(aside.getLeftGain(), gain, 1e-6F);
    EXPECT_NEAR(aside.getRightGain(), gain * 0.5F, 1e-5F);

    const Spatializer::Mix behind = spatializer.spatialize(listener, around(math::Math::kPi, 2.0F), {}, settings);
    EXPECT_NEAR(behind.pan, 0.0F, 1e-5F);

    const Spatializer::Mix inside = spatializer.spatialize(listener, {.position = {0.5F, 0.0F, 0.0F}}, {}, settings);
    EXPECT_NEAR(inside.pan, 0.5F, 1e-6F);
}

// The world measures the distance in three dimensions, in meters, by each fade model.
TEST_F(SpatializationTest, VoicesOfTheWorldFadeWithTheirDistanceInSpace) {
    using Model = Spatialization::Model;
    const Listener listener{.position = {1.0F, 2.0F, 3.0F}};
    const Emitter emitter{.position = {4.0F, 6.0F, 15.0F}};

    const Spatialization linear{.model = Model::Linear, .minDistance = 1.0F, .maxDistance = 25.0F, .panDistance = 1.0F};
    EXPECT_NEAR(spatializer.spatialize(listener, emitter, {}, linear).gain, 0.5F, 1e-6F);

    const Spatialization inverse{.model = Model::Inverse, .minDistance = 1.0F, .maxDistance = 500.0F, .panDistance = 1.0F};
    EXPECT_NEAR(spatializer.spatialize(listener, emitter, {}, inverse).gain, 1.0F / 13.0F, 1e-6F);

    const Spatialization exponential{.model = Model::Exponential, .minDistance = 1.0F, .maxDistance = 500.0F, .rolloff = 2.0F, .panDistance = 1.0F};
    EXPECT_NEAR(spatializer.spatialize(listener, emitter, {}, exponential).gain, 1.0F / 169.0F, 1e-6F);

    const Spatialization world = Spatialization::getDefault(Emitter::Space::World);
    EXPECT_EQ(world.model, Model::Inverse);
    EXPECT_EQ(world.minDistance, 1.0F);
    EXPECT_EQ(world.maxDistance, 500.0F);
    EXPECT_EQ(mixer.getSpatialization(Emitter::Space::World).speedOfSound, 343.0F);
}

// A cone sounds at full volume inside its inner angle, at the outer gain outside its outer angle and blends between them.
TEST_F(SpatializationTest, TheConeTurnsDownAListenerOutsideIt) {
    const Emitter::Cone cone{.innerAngle = math::Math::kHalfPi, .outerAngle = math::Math::kPi, .outerGain = 0.2F};
    EXPECT_EQ(cone.getGain(math::Math::radians(30.0F)), 1.0F);
    EXPECT_NEAR(cone.getGain(math::Math::radians(67.5F)), 0.6F, 1e-5F);
    EXPECT_EQ(cone.getGain(math::Math::radians(120.0F)), 0.2F);
    EXPECT_EQ(Emitter::Cone{}.getGain(math::Math::kPi), 1.0F);

    const Spatialization settings{.model = Spatialization::Model::Linear, .minDistance = 10.0F, .maxDistance = 20.0F, .panDistance = 1.0F};
    const Listener listener{};
    const Emitter facing{.position = {0.0F, 0.0F, -5.0F}, .direction = {0.0F, 0.0F, 1.0F}, .cone = cone};
    EXPECT_EQ(spatializer.spatialize(listener, facing, {}, settings).gain, 1.0F);

    const Emitter away{.position = {0.0F, 0.0F, -5.0F}, .direction = math::Vec3::forward(), .cone = cone};
    EXPECT_NEAR(spatializer.spatialize(listener, away, {}, settings).gain, 0.2F, 1e-6F);
}

// The highs of a voice fade outside its cone and with the air between it and the listener, which the plane leaves out by default.
TEST_F(SpatializationTest, TheConeAndTheAirMuffleTheHighs) {
    const Emitter::Cone cone{.innerAngle = math::Math::kHalfPi, .outerAngle = math::Math::kPi, .outerGain = 1.0F, .outerHighGain = 0.2F};
    EXPECT_EQ(cone.getHighGain(math::Math::radians(30.0F)), 1.0F);
    EXPECT_NEAR(cone.getHighGain(math::Math::radians(67.5F)), 0.6F, 1e-5F);
    EXPECT_EQ(cone.getHighGain(math::Math::radians(120.0F)), 0.2F);
    EXPECT_EQ(Emitter::Cone{}.getHighGain(math::Math::kPi), 1.0F);

    const Spatialization world = Spatialization::getDefault(Emitter::Space::World);
    EXPECT_EQ(world.getHighGain(0.5F), 1.0F);
    EXPECT_NEAR(world.getHighGain(21.0F), std::pow(10.0F, -0.05F), 1e-6F);
    EXPECT_NEAR(world.getHighGain(1000.0F), std::pow(10.0F, -0.05F * 499.0F / 20.0F), 1e-9F);
    EXPECT_EQ(Spatialization::getDefault(Emitter::Space::Plane).getHighGain(1400.0F), 1.0F);

    const Emitter away{.position = {0.0F, 0.0F, -21.0F}, .direction = math::Vec3::forward(), .cone = cone};
    const Spatializer::Mix mix = spatializer.spatialize({}, away, {}, world);
    EXPECT_NEAR(mix.highGain, 0.2F * std::pow(10.0F, -0.05F), 1e-6F);
}

// A voice whose highs fade through its high shelf loses a high tone and keeps a low one.
TEST_F(SpatializationTest, TheHighShelfOfAVoiceTakesItsHighsAway) {
    const Emitter behind{.position = {0.0F, 0.0F, -1.0F}, .direction = math::Vec3::forward(), .cone = {.innerAngle = 0.0F, .outerAngle = 0.0F, .outerGain = 1.0F, .outerHighGain = 0.0F}};
    const Mixer::VoiceId high = mixer.play(makeSine(12000.0F), {.loop = true, .emitter = Emitter{.position = {0.0F, 0.0F, -1.0F}}});
    std::array<float, 2> ears = settledEars(1024);
    EXPECT_NEAR(ears[0], 0.5F, 0.02F);

    mixer.setEmitter(high, behind);
    ears = settledEars(1024);
    EXPECT_LT(ears[0], 0.01F);
    mixer.stop(high);

    mixer.play(makeSine(100.0F), {.loop = true, .emitter = behind});
    ears = settledEars(1024);
    EXPECT_NEAR(ears[0], 0.5F, 0.03F);
    EXPECT_NEAR(ears[1], 0.5F, 0.03F);
}

// The world takes the speed of sound of air, 343 meters per second, so a voice that comes at a tenth of it sounds a ninth higher.
TEST_F(SpatializationTest, DopplerInTheWorldMovesAtTheSpeedOfSoundOfAir) {
    const Spatialization settings = Spatialization::getDefault(Emitter::Space::World);
    const Emitter emitter{.position = {100.0F, 0.0F, 0.0F}};
    const Listener listener{};
    EXPECT_NEAR(spatializer.spatialize(listener, emitter, {-34.3F, 0.0F, 0.0F}, settings).pitch, 343.0F / 308.7F, 1e-4F);
    EXPECT_NEAR(spatializer.spatialize(listener, emitter, {34.3F, 0.0F, 0.0F}, settings).pitch, 343.0F / 377.3F, 1e-4F);
    EXPECT_NEAR(spatializer.spatialize({.velocity = {34.3F, 0.0F, 0.0F}}, emitter, {}, settings).pitch, 1.1F, 1e-4F);

    // The velocity that an emitter gives takes the place of the one that the mixer measures.
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter{.position = {100.0F, 0.0F, 0.0F}, .velocity = math::Vec3{-34.3F, 0.0F, 0.0F}}});
    mixer.update(1.0F / 60.0F);
    const std::optional<Spatializer::Mix> given = mixer.getSpatialMix(voice);
    ASSERT_TRUE(given.has_value());
    EXPECT_NEAR(given->pitch, 343.0F / 308.7F, 1e-4F);

    // A voice without a velocity of its own gets the one that its movement between updates measures.
    const Mixer::VoiceId measured = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter{.position = {100.0F, 0.0F, 0.0F}}});
    mixer.setPosition(measured, math::Vec3{96.57F, 0.0F, 0.0F});
    mixer.update(0.1F);
    const std::optional<Spatializer::Mix> moved = mixer.getSpatialMix(measured);
    ASSERT_TRUE(moved.has_value());
    EXPECT_NEAR(moved->pitch, 343.0F / 308.7F, 1e-3F);
}

// A spatializer of a plugin replaces the default one, and every voice sounds as it says from then on.
TEST_F(SpatializationTest, APluginSpatializerReplacesTheDefaultOne) {
    mixer.setHeadphones(Mixer::Headphones::Disconnected);
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter{.position = {2.0F, 0.0F, 0.0F}}});
    EXPECT_NEAR(settledEars(256)[1], 0.25F, 0.01F);

    const auto replacement = std::make_shared<LeftSpatializer>();
    mixer.setSpatializer(replacement);
    EXPECT_EQ(mixer.getSpatializer(), replacement);
    const std::array<float, 2> ears = settledEars(256);
    EXPECT_NEAR(ears[0], 0.25F, 0.01F);
    EXPECT_NEAR(ears[1], 0.0F, 1e-4F);
    const std::optional<Spatializer::Mix> mix = mixer.getSpatialMix(voice);
    ASSERT_TRUE(mix.has_value());
    EXPECT_EQ(mix->pan, -1.0F);

    EXPECT_THROW(mixer.setSpatializer(nullptr), std::invalid_argument);
}

// Moving a voice keeps the velocity, direction and cone of its emitter and puts it in the space of the position.
TEST_F(SpatializationTest, MovingAVoiceKeepsTheRestOfItsEmitter) {
    const Emitter::Cone cone{.innerAngle = 1.0F, .outerAngle = 2.0F, .outerGain = 0.5F};
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter{.direction = math::Vec3::right(), .cone = cone}});
    mixer.setPosition(voice, math::Vec3{1.0F, 2.0F, 3.0F});
    std::optional<Emitter> emitter = mixer.getEmitter(voice);
    ASSERT_TRUE(emitter.has_value());
    EXPECT_EQ(emitter->space, Emitter::Space::World);
    EXPECT_EQ(emitter->position, (math::Vec3{1.0F, 2.0F, 3.0F}));
    EXPECT_EQ(emitter->direction, math::Vec3::right());
    EXPECT_EQ(emitter->cone.outerGain, 0.5F);

    mixer.setPosition(voice, math::Vec2{40.0F, 50.0F});
    emitter = mixer.getEmitter(voice);
    ASSERT_TRUE(emitter.has_value());
    EXPECT_EQ(emitter->space, Emitter::Space::Plane);
    EXPECT_EQ(emitter->position, (math::Vec3{40.0F, 50.0F, 0.0F}));

    const Mixer::VoiceId plain = mixer.play(makeTone(toFrames(1.0F)));
    EXPECT_FALSE(mixer.getEmitter(plain).has_value());
    EXPECT_FALSE(mixer.getSpatialMix(plain).has_value());
}

TEST_F(SpatializationTest, RefusesEmittersThatCannotSound) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true});
    EXPECT_THROW(mixer.setEmitter(voice, {.position = {nan, 0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setEmitter(voice, {.velocity = math::Vec3{0.0F, nan, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setEmitter(voice, {.direction = {}}), std::invalid_argument);
    EXPECT_THROW(mixer.setEmitter(voice, {.cone = {.innerAngle = 2.0F, .outerAngle = 1.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setEmitter(voice, {.cone = {.outerAngle = 7.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setEmitter(voice, {.cone = {.outerGain = 2.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setPosition(voice, math::Vec3{0.0F, 0.0F, nan}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(makeTone(toFrames(1.0F)), {.emitter = Emitter{.direction = {}}})), std::invalid_argument);

    // Nothing reached the voice, which stays where it was.
    EXPECT_FALSE(mixer.getEmitter(voice).has_value());
}

TEST_F(SpatializationTest, RefusesAListenerWithoutDirections) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_THROW(mixer.setListener({.position = {nan, 0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setListener({.forward = {}}), std::invalid_argument);
    EXPECT_THROW(mixer.setListener({.forward = math::Vec3::up()}), std::invalid_argument);
}

TEST_F(SpatializationTest, RejectsInvalidSettings) {
    using Model = Spatialization::Model;
    mixer.setSpatialization(Emitter::Space::Plane, {.model = Model::Inverse, .minDistance = 20.0F, .maxDistance = 400.0F, .rolloff = 2.0F});
    EXPECT_EQ(mixer.getSpatialization(Emitter::Space::Plane).model, Model::Inverse);
    EXPECT_EQ(mixer.getSpatialization(Emitter::Space::Plane).rolloff, 2.0F);
    EXPECT_EQ(mixer.getSpatialization(Emitter::Space::World).model, Model::Inverse);
    EXPECT_EQ(mixer.getSpatialization(Emitter::Space::World).maxDistance, 500.0F);

    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::Plane, {.model = Model::Exponential, .minDistance = 0.0F}), std::invalid_argument);
    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::World, {.rolloff = -1.0F}), std::invalid_argument);
    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::Plane, {.doppler = -1.0F}), std::invalid_argument);
    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::Plane, {.panDistance = 0.0F}), std::invalid_argument);
    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::World, {.speedOfSound = 0.0F}), std::invalid_argument);
    EXPECT_EQ(mixer.getSpatialization(Emitter::Space::Plane).maxDistance, 400.0F);
}

} // namespace haylen::audio
