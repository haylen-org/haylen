#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::audio {

class AudioInterruptionTest : public MixerFixture {
  protected:
    // An output whose playback the system holds while `held` is true, which only the frame thread reads.
    class HeldOutput final : public OutputProvider {
      public:
        [[nodiscard]] PlaybackClient open(const OutputClient::Request&, MixClient) override {
            return playback.getClient();
        }

        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 2;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return 0;
        }

        bool held = false;

      private:
        class Playback final : public PlaybackProvider {
          public:
            explicit Playback(const bool& value) noexcept : held(value) {}

            [[nodiscard]] PlaybackClient::Format getFormat() noexcept override {
                return {.sampleRate = kRate, .channels = 2, .periodFrames = 256, .periods = 4};
            }

            void start() noexcept override {}
            void stop() noexcept override {}

            [[nodiscard]] bool isInterrupted() noexcept override {
                return held;
            }

            void release() noexcept override {}

          private:
            const bool& held;
        };

        Playback playback{held};
    };

    // Counts the audio events the engine publishes.
    void listen(core::Engine& engine) {
        connections.push_back(engine.getEvents().on<Mixer::AudioInterrupted>([this](const Mixer::AudioInterrupted&, core::EventBus::Event&) { published.emplace_back("audioInterrupted"); }));
        connections.push_back(engine.getEvents().on<Mixer::AudioResumed>([this](const Mixer::AudioResumed&, core::EventBus::Event&) { published.emplace_back("audioResumed"); }));
        connections.push_back(engine.getEvents().on<Mixer::AudioRouteChanged>([this](const Mixer::AudioRouteChanged&, core::EventBus::Event&) { published.emplace_back("audioRouteChanged"); }));
    }

    std::vector<std::string> published;
    std::vector<core::Connection> connections;
};

TEST_F(AudioInterruptionTest, InterruptionsStopTheOutputUntilTheyEnd) {
    const Mixer::VoiceId paused = mixer.play(makeTone(toFrames(1.0F), 0.25F), {.loop = true});
    mixer.play(makeTone(toFrames(1.0F), 0.25F), {.loop = true});
    mixer.setPaused(paused, true);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);

    mixer.beginInterruption();
    mixer.beginInterruption();
    EXPECT_TRUE(mixer.isInterrupted());
    EXPECT_EQ(peak(256), 0.0F);
    std::vector<Mixer::BusStats> buses;
    mixer.readBusStats(buses);
    EXPECT_EQ(buses[Mixer::kSfx.value].paused, 2U);

    // The output stays stopped while the app is in the background, even after the interruption ends.
    mixer.suspendOutput();
    mixer.endInterruption();
    EXPECT_FALSE(mixer.isInterrupted());
    EXPECT_EQ(peak(256), 0.0F);
    mixer.resumeOutput();
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);
    EXPECT_TRUE(mixer.isPaused(paused));
    mixer.endInterruption();

    std::vector<Mixer::DeviceEvent> received;
    const core::ScopedConnection connection(mixer.deviceEventReceived.connect([&received](Mixer::DeviceEvent event) { received.push_back(event); }));
    mixer.reportDeviceEvent(Mixer::DeviceEvent::RouteChanged);
    mixer.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    EXPECT_TRUE(received.empty());
    mixer.update(1.0F / 60.0F);
    EXPECT_EQ(received, (std::vector<Mixer::DeviceEvent>{Mixer::DeviceEvent::RouteChanged, Mixer::DeviceEvent::InterruptionBegan}));
    EXPECT_FALSE(mixer.isInterrupted());
}

// A voice that starts while the system holds the audio waits with the others for the end of the interruption.
TEST_F(AudioInterruptionTest, VoicesThatStartDuringAnInterruptionWaitForItsEnd) {
    mixer.beginInterruption();
    const Mixer::VoiceId voice = mixer.play(makeTone(toFrames(1.0F), 0.25F), {.loop = true});
    std::vector<Mixer::BusStats> buses;
    mixer.readBusStats(buses);
    EXPECT_EQ(buses[Mixer::kSfx.value].paused, 1U);
    EXPECT_EQ(peak(256), 0.0F);

    mixer.endInterruption();
    mixer.readBusStats(buses);
    EXPECT_EQ(buses[Mixer::kSfx.value].paused, 0U);
    EXPECT_NEAR(settledPeak(256), 0.25F, 0.01F);
    EXPECT_FALSE(mixer.isPaused(voice));
}

TEST_F(AudioInterruptionTest, AnInactiveAppTakesTheAudioBackOnceItIsActive) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    listen(engine);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(1);
    EXPECT_TRUE(audio.isInterrupted());
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(1);
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted"}));

    // An interruption that ends while the app is inactive waits for the app to become active, because the system gives the audio back only to an active app.
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    fixture.frames(1);
    EXPECT_TRUE(audio.isInterrupted());
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    audio.reportDeviceEvent(Mixer::DeviceEvent::RouteChanged);
    fixture.frames(1);
    EXPECT_EQ(published.back(), "audioRouteChanged");
    EXPECT_EQ(published.size(), 3U);

    // Because iOS does not always report the end of an interruption, becoming active again brings the audio back anyway.
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(1);
    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed", "audioRouteChanged", "audioInterrupted", "audioResumed"}));
}

// The music of an app that plays in the background goes on once a phone call ends, while the person still uses another app.
TEST_F(AudioInterruptionTest, AnAppThatPlaysInTheBackgroundTakesTheAudioBackThere) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    engine.setBackgroundAudio(true);
    listen(engine);
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    ASSERT_EQ(engine.getAppState(), core::Engine::AppState::Background);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(1);
    EXPECT_TRUE(audio.isInterrupted());

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    fixture.frames(1);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));
}

TEST_F(AudioInterruptionTest, PlatformInterruptionsTakeTheSamePath) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    listen(engine);

    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_EQ(engine.getAppState(), core::Engine::AppState::Inactive);
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));

    // The device and the platform often report the same interruption, and it still pauses, resumes and publishes once.
    published.clear();
    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(1);
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    fixture.frames(1);
    EXPECT_TRUE(audio.isInterrupted());
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    fixture.frames(1);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));

    engine.setPaused(true);
    EXPECT_TRUE(audio.isProcessPaused());
    engine.setPaused(false);
    EXPECT_FALSE(audio.isProcessPaused());
}

// The audio session of a web page tells an interruption through its playback, which pauses the sound without taking the app out of its active state, as the audio session of an iPhone does.
TEST_F(AudioInterruptionTest, APlaybackThatTheSystemHoldsPausesTheSoundOfAnActiveApp) {
    HeldOutput output;
    test::EngineFixture fixture({}, nullptr, {.audioOutput = output.getClient()});
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    ASSERT_TRUE(fixture.frameUntil([&audio] { return audio.isOutputAvailable(); }));
    listen(engine);

    output.held = true;
    fixture.frames(2);
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_EQ(engine.getAppState(), core::Engine::AppState::Active);

    output.held = false;
    ASSERT_TRUE(fixture.frameUntil([&audio] { return !audio.isInterrupted() && audio.isOutputAvailable(); }));
    fixture.frames(2);
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));
}

} // namespace haylen::audio
