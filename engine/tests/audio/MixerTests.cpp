#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Effect.hpp"
#include "haylen/audio/Emitter.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Tap.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::audio {

class MixerTest : public MixerFixture {
  protected:
    // Counts the frames that the mix hands the effects of a bus.
    class Counter final : public Effect {
      public:
        std::uint64_t frames = 0;

        [[nodiscard]] float getTail() const noexcept override {
            return 0.0F;
        }

      private:
        std::uint32_t channels = 0;

        void prepare(std::uint32_t, std::uint32_t count) override {
            channels = count;
        }
        void process(const float* input, float* output, std::uint32_t count) noexcept override {
            std::copy_n(input, static_cast<std::size_t>(count) * channels, output);
            frames += count;
        }
    };

    static constexpr float kUpdate = 0.05F;

    // The updates until a voice of half a second ends.
    [[nodiscard]] static int countUpdatesOfAVoice(Mixer& timed) {
        const Mixer::VoiceId voice = timed.play(makeTone(toFrames(0.5F)));
        int updates = 0;
        while (timed.isActive(voice) && updates < 100) {
            timed.update(kUpdate);
            ++updates;
        }

        return updates;
    }
};

// A server plays no sound, so its mixer costs nothing until something plays, and a voice then ends after the same updates as in a mix that never rested.
TEST_F(MixerTest, RestsWithoutADeviceWhileNothingMoves) {
    Mixer timed({.device = false, .keepsTime = true, .sampleRate = kRate, .maxVoices = 4}, jobs);
    const auto counter = std::make_shared<Counter>();
    timed.addBusEffect(Mixer::kMaster, counter);
    const int updates = countUpdatesOfAVoice(timed);
    EXPECT_GE(updates, 10);
    EXPECT_LE(updates, 12);
    for (int index = 0; index < 400; ++index) {
        timed.update(kUpdate);
    }

    const std::uint64_t rested = counter->frames;
    EXPECT_LT(rested, toFrames(12.0F));
    timed.update(kUpdate);
    EXPECT_EQ(counter->frames, rested);
    EXPECT_EQ(countUpdatesOfAVoice(timed), updates);
    EXPECT_GT(counter->frames, rested);

    // A fade without a voice moves too, so the next voice starts where the fade ended.
    for (int index = 0; index < 400; ++index) {
        timed.update(kUpdate);
    }

    const std::uint64_t still = counter->frames;
    timed.setBusVolume(Mixer::kSfx, 0.5F, 20.0F);
    for (int index = 0; index < 400; ++index) {
        timed.update(kUpdate);
    }

    EXPECT_NEAR(static_cast<double>(counter->frames - still), static_cast<double>(toFrames(20.0F)), static_cast<double>(toFrames(0.1F)));

    // A tap hears every frame, also when nothing plays.
    const std::shared_ptr<Tap> tap = timed.tapMaster(kRate);
    timed.update(kUpdate);
    EXPECT_EQ(tap->getAvailableFrames(), toFrames(kUpdate));
}

TEST_F(MixerTest, MixesVoicesThroughBuses) {
    const Sound sound = makeTone(toFrames(1.0F));
    const Mixer::VoiceId voice = mixer.play(sound);
    EXPECT_TRUE(mixer.isActive(voice));
    EXPECT_NEAR(peak(256), 0.5F, 0.01F);

    mixer.setBusVolume(Mixer::kSfx, 0.0F);
    EXPECT_EQ(settledPeak(256), 0.0F);
    EXPECT_EQ(mixer.getBusVolume(Mixer::kSfx), 0.0F);
    mixer.setBusVolume(Mixer::kSfx, 1.0F);
    mixer.setBusMuted(Mixer::kMaster, true);
    EXPECT_TRUE(mixer.isBusMuted(Mixer::kMaster));
    EXPECT_EQ(settledPeak(256), 0.0F);
    mixer.setBusMuted(Mixer::kMaster, false);
    mixer.setVolume(voice, 0.5F);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);

    // The output mute silences everything after the buses and leaves their mutes alone.
    mixer.setOutputMuted(true);
    EXPECT_TRUE(mixer.isOutputMuted());
    EXPECT_FALSE(mixer.isBusMuted(Mixer::kMaster));
    EXPECT_EQ(settledPeak(256), 0.0F);
    mixer.setOutputMuted(false);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);

    EXPECT_EQ(mixer.getSampleRate(), kRate);
    EXPECT_EQ(mixer.getChannels(), 2U);
    EXPECT_FALSE(mixer.hasDevice());
    EXPECT_EQ(mixer.getBuses(), (std::vector<Mixer::BusId>{Mixer::kMaster, Mixer::kMusic, Mixer::kSfx, Mixer::kUi, Mixer::kAmbience}));
    EXPECT_EQ(mixer.findBus("ambience"), Mixer::kAmbience);
    EXPECT_EQ(mixer.getBusName(Mixer::kUi), "ui");
}

// Loud voices add up past full scale inside the mix, which only the limiter of the master bus or the output brings back, so a bus that a volume slider lowered hands on the whole wave.
TEST_F(MixerTest, NeverClipsABusWhoseVolumeMoved) {
    const Sound sine = makeSine(480.0F, 0.7F);
    for (int count = 0; count < 4; ++count) {
        mixer.play(sine, {.loop = true});
    }

    EXPECT_NEAR(settledPeak(4800), 2.8F, 0.01F);
    mixer.setBusVolume(Mixer::kSfx, 0.8F);
    EXPECT_NEAR(settledPeak(4800), 2.24F, 0.01F);
    mixer.setBusVolume(Mixer::kSfx, 1.0F);
    EXPECT_NEAR(settledPeak(4800), 2.8F, 0.01F) << "A bus that went back to full volume plays as one that never moved.";
}

// A step between two samples is a click, so a volume that jumps and a mute glide, while a bus that plays nothing takes them at once.
TEST_F(MixerTest, GlidesTheVolumeAndTheMuteOfABus) {
    const Sound tone = makeTone(toFrames(1.0F));
    mixer.setBusVolume(Mixer::kSfx, 0.0F);
    const Mixer::VoiceId voice = mixer.play(tone, {.loop = true});
    EXPECT_EQ(peak(480), 0.0F) << "The first sound after a change already plays at the new volume.";

    mixer.setBusVolume(Mixer::kSfx, 1.0F);
    const float rise = largestStep(4800);
    mixer.setBusMuted(Mixer::kSfx, true);
    const float mute = largestStep(4800);
    mixer.setBusMuted(Mixer::kSfx, false);
    const float unmute = largestStep(4800);
    for (const float step : {rise, mute, unmute}) {
        EXPECT_GT(step, 0.0F);
        EXPECT_LT(step, 0.002F);
    }

    // A fade that the app asks for runs whole, also from silence.
    mixer.stop(voice);
    peak(4800);
    mixer.setBusVolume(Mixer::kSfx, 0.0F);
    peak(4800);
    mixer.setBusVolume(Mixer::kSfx, 1.0F, 0.2F);
    mixer.play(tone, {.loop = true});
    EXPECT_NEAR(peak(toFrames(0.1F)), 0.25F, 0.01F);
    EXPECT_NEAR(peak(toFrames(0.11F)), 0.5F, 0.001F);
}

TEST_F(MixerTest, DeliversEveryDeviceEventWhenAListenerFails) {
    std::vector<Mixer::DeviceEvent> heard;
    // clang-format off
    const core::Connection connection = mixer.deviceEventReceived.connect([&heard](Mixer::DeviceEvent event) {
        heard.push_back(event);

        if (event == Mixer::DeviceEvent::InterruptionBegan) {
            throw std::runtime_error("The listener failed.");
        }
    });
    // clang-format on
    mixer.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    mixer.reportDeviceEvent(Mixer::DeviceEvent::RouteChanged);
    EXPECT_THROW(mixer.update(0.0F), std::runtime_error);
    EXPECT_EQ(heard, (std::vector{Mixer::DeviceEvent::InterruptionBegan, Mixer::DeviceEvent::RouteChanged}));
}

TEST_F(MixerTest, ReleasesVoicesWhenTheyFinish) {
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(0.05F)));
    EXPECT_EQ(mixer.getVoiceCount(), 1U);
    EXPECT_GT(mixer.getTime(voice), -1.0F);

    peak(toFrames(0.1F));
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 0U);
    EXPECT_FALSE(mixer.isActive(voice));
    EXPECT_EQ(mixer.getTime(voice), 0.0F);

    const Mixer::VoiceId looping = mixer.play(makeTone(toFrames(0.05F)), {.loop = true});
    peak(toFrames(0.2F));
    mixer.update(1.0F / 60.0F);
    EXPECT_TRUE(mixer.isActive(looping));
}

TEST_F(MixerTest, PlaysNothingFromAStartPastTheEndOfItsSound) {
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(0.05F)), {.startAt = 1.0F});
    EXPECT_EQ(peak(toFrames(0.02F)), 0.0F);
    mixer.update(1.0F / 60.0F);
    EXPECT_FALSE(mixer.isActive(voice));
}

TEST_F(MixerTest, ControlsPlayback) {
    const Sound sound = makeTone(toFrames(0.1F));

    const Mixer::VoiceId fast = mixer.play(sound, {.pitch = 2.0F});
    const Mixer::VoiceId late = mixer.play(sound, {.startAt = 0.09F});
    const Mixer::VoiceId normal = mixer.play(makeTone(toFrames(1.0F)));
    peak(toFrames(0.08F));
    mixer.update(1.0F / 60.0F);
    EXPECT_FALSE(mixer.isActive(fast));
    EXPECT_FALSE(mixer.isActive(late));
    EXPECT_TRUE(mixer.isActive(normal));

    mixer.setVolume(normal, 0.5F);
    mixer.setPan(normal, -0.25F);
    EXPECT_EQ(mixer.getVolume(normal), 0.5F);
    EXPECT_EQ(mixer.getPan(normal), -0.25F);
    mixer.setVolume(normal, 1.0F);
    mixer.setPan(normal, 0.0F);

    mixer.setPaused(normal, true);
    EXPECT_EQ(settledPeak(256), 0.0F);
    mixer.update(1.0F / 60.0F);
    EXPECT_TRUE(mixer.isActive(normal));
    mixer.setPaused(normal, false);
    EXPECT_GT(settledPeak(256), 0.0F);
    mixer.stop(normal);
    EXPECT_EQ(settledPeak(256), 0.0F);

    const Mixer::VoiceId fading = mixer.play(sound, {.loop = true, .fadeIn = 0.5F});
    EXPECT_LT(peak(480), 0.05F);
    EXPECT_NEAR(peak(toFrames(0.6F)), 0.5F, 0.01F);
    mixer.stop(fading, 0.05F);
    EXPECT_FALSE(mixer.isActive(fading)) << "A stopped voice is over while it fades out.";
    EXPECT_GT(peak(480), 0.0F);
    peak(toFrames(0.1F));
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 0U);

    mixer.setPitch(fading, 3.0F);
    mixer.setPan(fading, 1.0F);
    mixer.setVolume(fading, 1.0F);
    mixer.setPosition(fading, math::Vec2{});
    mixer.setPaused(fading, true);
    mixer.stop(fading);
    EXPECT_FALSE(mixer.isActive(fading));
    EXPECT_EQ(mixer.getVolume(fading), 0.0F);
    EXPECT_EQ(mixer.getPan(fading), 0.0F);
}

TEST_F(MixerTest, VariesPitchWithinTheRange) {
    const Sound sound = makeTone(toFrames(1.0F));
    mixer.seedVariation(42);
    std::vector<float> pitches;
    for (int play = 0; play < 6; ++play) {
        const Mixer::VoiceId voice = mixer.play(sound, {.pitch = 1.2F, .pitchVariation = 0.1F});
        pitches.push_back(mixer.getPitch(voice));
        mixer.stop(voice);
    }

    for (const float pitch : pitches) {
        EXPECT_GE(pitch, 1.1F);
        EXPECT_LE(pitch, 1.3F);
    }

    EXPECT_NE(pitches.front(), pitches.back());

    mixer.seedVariation(42);
    const Mixer::VoiceId again = mixer.play(sound, {.pitch = 1.2F, .pitchVariation = 0.1F});
    EXPECT_EQ(mixer.getPitch(again), pitches.front());
    EXPECT_EQ(mixer.getPitch(mixer.play(sound, {.pitch = 0.8F})), 0.8F);
    EXPECT_EQ(mixer.getPitch(9999), 0.0F);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.pitch = 1.0F, .pitchVariation = 1.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.pitchVariation = -0.1F})), std::invalid_argument);
}

TEST_F(MixerTest, RejectsValuesThatAreNotFinite) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();
    const Sound sound = makeTone(toFrames(1.0F));
    const Mixer::VoiceId voice = mixer.play(sound, {.loop = true});

    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.volume = nan})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.pitch = 0.0F})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.pitch = infinity})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.pitchVariation = nan})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.pan = infinity})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.fadeIn = infinity})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.startAt = nan})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.play(sound, {.emitter = Emitter::onPlane({nan, 0.0F})})), std::invalid_argument);
    EXPECT_THROW(mixer.setVolume(voice, infinity), std::invalid_argument);
    EXPECT_THROW(mixer.setPitch(voice, nan), std::invalid_argument);
    EXPECT_THROW(mixer.setPitch(voice, -1.0F), std::invalid_argument);
    EXPECT_THROW(mixer.setPan(voice, nan), std::invalid_argument);
    EXPECT_THROW(mixer.setPosition(voice, math::Vec2{0.0F, infinity}), std::invalid_argument);
    EXPECT_THROW(mixer.setListener({.position = {nan, 0.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(mixer.setBusVolume(Mixer::kSfx, infinity), std::invalid_argument);
    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::Plane, {.doppler = 1.0F, .speedOfSound = infinity}), std::invalid_argument);

    // Nothing reached the mix, so the voice still plays as it did.
    EXPECT_EQ(mixer.getVoiceCount(), 1U);
    EXPECT_NEAR(settledPeak(256), 0.5F, 0.01F);
}

TEST_F(MixerTest, PansAndAttenuatesPositionalVoices) {
    mixer.setSpatialization(Emitter::Space::Plane, {.minDistance = 100.0F, .maxDistance = 200.0F, .panDistance = 200.0F});
    mixer.setListener({.position = {10.0F, 10.0F, 0.0F}});
    EXPECT_EQ(mixer.getListener().position, math::Vec3(10.0F, 10.0F, 0.0F));

    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)), {.loop = true, .emitter = Emitter::onPlane({400.0F, 10.0F})});
    EXPECT_EQ(settledPeak(256), 0.0F);

    mixer.setListener({.position = {330.0F, 10.0F, 0.0F}});
    mixer.update(1.0F / 60.0F);
    EXPECT_GT(settledPeak(256), 0.4F);

    mixer.setPosition(voice, math::Vec2{-1000.0F, 10.0F});
    mixer.setListener({.position = {-1150.0F, 10.0F, 0.0F}});
    mixer.update(1.0F / 60.0F);
    const float mixed = settledPeak(256);
    EXPECT_GT(mixed, 0.0F);
    EXPECT_LT(mixed, 0.5F);

    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::Plane, {.minDistance = 50.0F, .maxDistance = 50.0F}), std::invalid_argument);
    EXPECT_THROW(mixer.setSpatialization(Emitter::Space::Plane, {.minDistance = -1.0F, .maxDistance = 50.0F}), std::invalid_argument);
}

TEST_F(MixerTest, CrossfadesMusic) {
    const Sound first = makeTone(toFrames(1.0F));
    const Sound second = makeTone(toFrames(1.0F), 0.25F);

    mixer.playMusic(first, {.fade = 0.05F});
    EXPECT_EQ(mixer.getMusic(), first);
    mixer.playMusic(first, {.volume = 0.5F});
    EXPECT_EQ(mixer.getVoiceCount(), 1U);

    mixer.playMusic(second, {.fade = 0.05F});
    EXPECT_EQ(mixer.getVoiceCount(), 2U);
    peak(toFrames(0.1F));
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 1U);
    EXPECT_EQ(mixer.getMusic(), second);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);

    mixer.stopMusic(0.0F);
    mixer.update(1.0F / 60.0F);
    EXPECT_FALSE(mixer.getMusic().isValid());
    mixer.stopMusic();
}

TEST_F(MixerTest, ControlsMusicThroughItsVoice) {
    const Sound first = makeTone(toFrames(1.0F));
    const Sound second = makeTone(toFrames(1.0F), 0.25F);

    // The voice of the track pauses the music alone, and asking for the same track keeps it paused.
    const Mixer::VoiceId music = mixer.playMusic(first, {.fade = 0.0F});
    const Mixer::VoiceId effect = mixer.play(second, {.loop = true});
    mixer.setPaused(music, true);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);
    EXPECT_EQ(mixer.playMusic(first, {.volume = 0.5F}), music);
    EXPECT_TRUE(mixer.isPaused(music));
    EXPECT_EQ(mixer.getMusic(), first);
    mixer.setPaused(music, false);
    EXPECT_NEAR(settledPeak(256), 0.5F, 0.01F);
    mixer.stop(effect);

    // The next track replaces a paused one and plays.
    mixer.setPaused(music, true);
    const Mixer::VoiceId next = mixer.playMusic(second, {.fade = 0.0F});
    EXPECT_NE(next, music);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);
    mixer.update(1.0F / 60.0F);
    EXPECT_FALSE(mixer.isActive(music));

    // Stopping the voice ends the music while it fades out, so asking for the track again starts it over.
    mixer.stop(next, 0.5F);
    EXPECT_FALSE(mixer.getMusic().isValid());
    EXPECT_NE(mixer.playMusic(second), next);
    EXPECT_EQ(mixer.getMusic(), second);
}

TEST_F(MixerTest, KeepsTheMusicWhenTheLimitOfTheNextTrackRefusesIt) {
    const Sound theme = makeTone(toFrames(1.0F));
    const Sound calm = makeTone(toFrames(1.0F), 0.25F);
    mixer.setLimit(theme, {.cooldown = 10.0F});
    mixer.playMusic(theme, {.fade = 0.0F});
    mixer.stopMusic(0.0F);
    EXPECT_FALSE(mixer.isActive(mixer.playMusic(theme, {.fade = 0.0F})));
    EXPECT_FALSE(mixer.getMusic().isValid());

    const Mixer::VoiceId playing = mixer.playMusic(calm, {.fade = 0.0F});
    EXPECT_FALSE(mixer.isActive(mixer.playMusic(theme, {.fade = 0.0F})));
    EXPECT_TRUE(mixer.isActive(playing));
    EXPECT_EQ(mixer.getMusic(), calm);
}

// A player moves through a track with the cursor of its voice, which stays within the sound, and a music track starts where the app asks.
TEST_F(MixerTest, MovesTheCursorOfAVoice) {
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F)));
    mixer.setTime(voice, 0.5F);
    peak(toFrames(0.1F));
    EXPECT_NEAR(mixer.getTime(voice), 0.6F, 0.02F);
    mixer.setTime(voice, -2.0F);
    peak(toFrames(0.1F));
    EXPECT_NEAR(mixer.getTime(voice), 0.1F, 0.02F);
    mixer.setTime(voice, 5.0F);
    peak(toFrames(0.1F));
    mixer.update(1.0F / 60.0F);
    EXPECT_FALSE(mixer.isActive(voice)) << "A cursor past the end ends the sound.";
    mixer.setTime(voice, 0.0F);
    EXPECT_THROW(mixer.setTime(voice, std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);

    const Mixer::VoiceId music = mixer.playMusic(makeTone(toFrames(2.0F)), {.fade = 0.0F, .startAt = 1.5F});
    peak(toFrames(0.1F));
    EXPECT_NEAR(mixer.getTime(music), 1.6F, 0.02F);
    mixer.setPaused(music, true);
    mixer.setTime(music, 0.5F);
    peak(toFrames(0.1F));
    EXPECT_NEAR(mixer.getTime(music), 0.5F, 0.02F);
    mixer.setPaused(music, false);
    peak(toFrames(0.1F));
    EXPECT_NEAR(mixer.getTime(music), 0.6F, 0.02F);
}

TEST_F(MixerTest, ReadsTheCursorOfAVoiceWhileTheMixingThreadMovesIt) {
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(0.25F)), {.loop = true});
    std::atomic<bool> done{false};
    // clang-format off
    std::thread mixing([this, &done] {
        for (int block = 0; block < 400; ++block) {
            peak(256);
        }

        done = true;
    });
    // clang-format on
    double latest = 0.0;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done && std::chrono::steady_clock::now() < deadline) {
        latest = std::max(latest, mixer.getTime(voice));
    }

    mixing.join();
    EXPECT_TRUE(done) << "The mixing thread did not finish its blocks in time.";
    EXPECT_LE(latest, 0.25);
    EXPECT_GT(mixer.getTime(voice), 0.0F);
}

TEST_F(MixerTest, FailedPlaysLeaveEveryVoicePlaying) {
    const Sound track = makeTone(toFrames(1.0F));
    const Mixer::VoiceId music = mixer.playMusic(track, {.fade = 0.0F});
    EXPECT_THROW(mixer.playMusic(Sound{}), std::invalid_argument);
    EXPECT_THROW(mixer.playMusic(makeTone(10), {.bus = Mixer::BusId{99}}), std::invalid_argument);
    EXPECT_EQ(mixer.getMusic(), track);
    EXPECT_TRUE(mixer.isActive(music));

    // A full mixer makes room only for a voice that plays.
    std::vector<Mixer::VoiceId> voices;
    for (int index = 0; index < 7; ++index) {
        voices.push_back(mixer.play(track));
    }

    const auto busy = std::make_shared<FilterEffect>(FilterEffect::Kind::Lowpass, FilterEffect::Settings{});
    mixer.addBusEffect(Mixer::kUi, busy);
    EXPECT_THROW(static_cast<void>(mixer.play(track, {.effects = {busy}})), std::invalid_argument);
    EXPECT_EQ(mixer.getVoiceCount(), 8U);
    EXPECT_TRUE(mixer.isActive(voices.front()));
}

TEST_F(MixerTest, StealsTheOldestVoiceWhenFull) {
    const Sound sound = makeTone(toFrames(1.0F));
    mixer.playMusic(sound);
    std::vector<Mixer::VoiceId> voices;
    for (int index = 0; index < 8; ++index) {
        voices.push_back(mixer.play(sound));
    }

    EXPECT_TRUE(mixer.getMusic().isValid());
    EXPECT_FALSE(mixer.isActive(voices[0]));
    EXPECT_TRUE(mixer.isActive(voices[7]));

    // The stolen voice fades out over the declick ramp before it leaves.
    peak(toFrames(Mixer::kDeclickSeconds) + 1024);
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 8U);
    mixer.stopAll();
    peak(toFrames(Mixer::kDeclickSeconds) + 1024);
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 0U);
}

// A stop of every voice with a long fade leaves a voice that already stops its own ramp, and a stop without a fade cuts a long one short.
TEST_F(MixerTest, AnotherStopEndsAVoiceOnlySooner) {
    const Sound sound = makeTone(toFrames(1.0F));
    mixer.stop(mixer.play(sound));
    mixer.stopAll(0.5F);
    peak(toFrames(Mixer::kDeclickSeconds) + 1024);
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 0U);

    const Mixer::VoiceId slow = mixer.play(sound);
    mixer.stop(slow, 0.5F);
    peak(256);
    mixer.stop(slow);
    peak(toFrames(Mixer::kDeclickSeconds) + 1024);
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(mixer.getVoiceCount(), 0U);
}

TEST_F(MixerTest, LimitsTheVoicesOfOneSound) {
    const Sound coin = makeTone(toFrames(1.0F));
    const Sound other = makeTone(toFrames(1.0F));
    mixer.setLimit(coin, {.voices = 3});
    const Mixer::VoiceId first = mixer.play(coin, {.volume = 0.2F});
    const Mixer::VoiceId second = mixer.play(coin, {.volume = 0.9F});
    const Mixer::VoiceId third = mixer.play(coin, {.volume = 0.1F});
    const Mixer::VoiceId kept = mixer.play(other);
    const Mixer::VoiceId fourth = mixer.play(coin);
    EXPECT_FALSE(mixer.isActive(first));
    EXPECT_TRUE(mixer.isActive(second) && mixer.isActive(third) && mixer.isActive(fourth) && mixer.isActive(kept));

    // The quietest voice of the sound goes first, and a limit that steals nothing starts nothing.
    mixer.setLimit(coin, {.voices = 3, .steal = Mixer::Limit::Steal::Quietest});
    const Mixer::VoiceId fifth = mixer.play(coin);
    EXPECT_FALSE(mixer.isActive(third));
    EXPECT_TRUE(mixer.isActive(second));
    mixer.setLimit(coin, {.voices = 3, .steal = Mixer::Limit::Steal::None});
    EXPECT_FALSE(mixer.isActive(mixer.play(coin)));
    EXPECT_TRUE(mixer.isActive(fifth));
    const std::optional<Mixer::Limit> limit = mixer.getLimit(coin);
    ASSERT_TRUE(limit);
    EXPECT_EQ(limit->steal, Mixer::Limit::Steal::None);

    // A play within the cooldown starts nothing, and one after it plays.
    mixer.stopAll();
    mixer.setLimit(coin, {.cooldown = 0.03F});
    mixer.update(0.04F);
    EXPECT_TRUE(mixer.isActive(mixer.play(coin)));
    EXPECT_FALSE(mixer.isActive(mixer.play(coin)));
    mixer.update(0.04F);
    EXPECT_TRUE(mixer.isActive(mixer.play(coin)));
    mixer.setLimit(coin, {});
    EXPECT_FALSE(mixer.getLimit(coin).has_value());
    EXPECT_THROW(mixer.setLimit(Sound{}, {.voices = 1}), std::invalid_argument);
    EXPECT_THROW(mixer.setLimit(coin, {.cooldown = -1.0F}), std::invalid_argument);
}

TEST_F(MixerTest, StealsTheLowestPriorityFirst) {
    const Sound sound = makeTone(toFrames(1.0F));
    std::vector<Mixer::VoiceId> voices;
    for (int index = 0; index < 8; ++index) {
        voices.push_back(mixer.play(sound, {.priority = index == 5 ? std::uint8_t{10} : std::uint8_t{200}}));
    }

    const Mixer::VoiceId important = mixer.play(sound, {.priority = 250});
    EXPECT_FALSE(mixer.isActive(voices[5]));
    EXPECT_TRUE(mixer.isActive(voices[0]));
    EXPECT_TRUE(mixer.isActive(important));
}

TEST_F(MixerTest, StopsAndPausesWithoutDiscontinuities) {
    const Mixer::VoiceId voice = mixer.play(makeSine(440.0F), {.loop = true});
    peak(toFrames(0.1F));
    // clang-format off
    const auto largestStep = [this](std::size_t frames) {
        const std::vector<float> samples = renderLeft(frames);
        float largest = 0.0F;
        for (std::size_t index = 1; index < samples.size(); ++index) {
            largest = std::max(largest, std::abs(samples[index] - samples[index - 1]));
        }

        return largest;
    };
    // clang-format on

    // A sine of 440 hertz at 0.5 moves less than 0.03 between two samples, and a cut far from zero would jump by up to 0.5.
    mixer.setPaused(voice, true);
    EXPECT_LT(largestStep(2048), 0.04F);
    mixer.setPaused(voice, false);
    EXPECT_LT(largestStep(2048), 0.04F);
    mixer.stop(voice);
    EXPECT_LT(largestStep(2048), 0.04F);
}

TEST_F(MixerTest, ManagesBusesAndRejectsInvalidUse) {
    const Mixer::BusId footsteps = mixer.addBus("footsteps", {.parent = Mixer::kSfx});
    EXPECT_EQ(mixer.getBuses().back(), footsteps);
    EXPECT_EQ(mixer.findBus("footsteps"), footsteps);
    EXPECT_FALSE(mixer.findBus("missing"));
    mixer.play(makeTone(toFrames(1.0F)), {.bus = footsteps});
    mixer.setBusVolume(Mixer::kSfx, 0.5F, 0.0F);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);

    EXPECT_THROW(mixer.addBus("footsteps"), std::invalid_argument);
    EXPECT_THROW(mixer.addBus(""), std::invalid_argument);
    EXPECT_THROW(mixer.addBus("steps", {.parent = Mixer::BusId{99}}), std::invalid_argument);
    EXPECT_THROW(mixer.play(makeTone(10), {.bus = Mixer::BusId{99}}), std::invalid_argument);
    EXPECT_THROW(mixer.play(Sound{}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(mixer.getBusVolume(Mixer::BusId{99})), std::invalid_argument);
    EXPECT_THROW(Mixer({.device = false, .sampleRate = 0}, jobs), std::invalid_argument);
    EXPECT_THROW(Mixer({.device = false, .maxVoices = 0}, jobs), std::invalid_argument);

    mixer.suspendOutput();
    mixer.resumeOutput();
}

TEST_F(MixerTest, ABusLeavesWithItsOwnerWhileItsVoicesAndBusesGoOnInItsParent) {
    core::LifetimeSource scene;
    const Mixer::BusId steps = mixer.addBus("steps", {.parent = Mixer::kSfx, .owner = scene.getLifetime()});
    const Mixer::BusId gravel = mixer.addBus("gravel", {.parent = steps});
    mixer.setBusVolume(steps, 0.0F);
    const Mixer::VoiceId walk = mixer.play(makeTone(toFrames(1.0F), 0.2F), {.bus = steps, .loop = true});
    const Mixer::VoiceId run = mixer.play(makeTone(toFrames(1.0F), 0.3F), {.bus = gravel, .loop = true});
    mixer.setSend(mixer.play(makeTone(toFrames(1.0F), 0.1F), {.bus = Mixer::kUi, .loop = true}), steps, 1.0F);
    EXPECT_NEAR(settledPeak(256), 0.1F, 0.01F);

    scene.end();
    EXPECT_FALSE(mixer.hasBus(steps));
    EXPECT_EQ(mixer.getVoiceBus(walk), Mixer::kSfx);
    EXPECT_EQ(mixer.getVoiceBus(run), gravel);
    EXPECT_NEAR(settledPeak(256), 0.6F, 0.01F);

    // The bus under it plays through the parent now, and no new bus takes the id of the one that left.
    mixer.setBusVolume(Mixer::kSfx, 0.0F);
    EXPECT_NEAR(settledPeak(256), 0.1F, 0.01F);
    EXPECT_NE(mixer.addBus("steps"), steps);
    EXPECT_THROW(mixer.removeBus(Mixer::kSfx), std::invalid_argument);
}

TEST_F(MixerTest, ABusOfReloadedCodeTakesWhatPlayedOnTheOneItReplaces) {
    core::LifetimeSource before;
    const Mixer::BusId replaced = mixer.addBus("steps", {.parent = Mixer::kSfx, .owner = before.getLifetime()});
    const Mixer::BusId gravel = mixer.addBus("gravel", {.parent = replaced});
    mixer.setBusVolume(replaced, 0.5F);
    const Mixer::VoiceId run = mixer.play(makeTone(toFrames(1.0F), 0.4F), {.bus = gravel, .loop = true});
    EXPECT_THROW(mixer.addBus("steps"), std::invalid_argument);

    before.setRetiring(true);
    const Mixer::BusId steps = mixer.addBus("steps", {.parent = Mixer::kUi});
    EXPECT_EQ(mixer.findBus("steps"), steps);
    before.end();
    EXPECT_EQ(mixer.getVoiceBus(run), gravel);
    EXPECT_NEAR(settledPeak(256), 0.2F, 0.01F);
    mixer.setBusVolume(Mixer::kUi, 0.0F);
    EXPECT_EQ(settledPeak(256), 0.0F);
}

} // namespace haylen::audio
