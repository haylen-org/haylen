#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/MixClient.hpp"
#include "haylen/audio/OutputProvider.hpp"
#include "haylen/audio/PlaybackProvider.hpp"
#include "haylen/audio/SessionClient.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/platform/AudioSessionClient.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/test/FakePlatformAudioSession.hpp"
#include "runtime/Player.hpp"
#include "support/EngineFixture.hpp"
#include "support/ProcessServices.hpp"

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

    // The options of an app whose platform has the session, which answers the asks for the sound as the test tells it.
    [[nodiscard]] static test::EngineFixture::Options withSession(test::FakePlatformAudioSession& session) {
        return {.processPlugins = test::ProcessServices::provide(platform::AudioSessionClient::kName, session.getObject())};
    }

    // Asks for the sound and keeps the state of the answer in the list.
    void ask(core::Engine& engine) {
        engine.getClient<SessionClient>().endInterruption(platform::ContractAnswers::make([this](const platform::SystemAnswer& answer) { answers.push_back(answer); }));
    }

    // Counts the audio events the engine publishes.
    void listen(core::Engine& engine) {
        connections.push_back(engine.getEvents().on<Mixer::AudioInterrupted>([this](const Mixer::AudioInterrupted&, core::EventBus::Event&) { published.emplace_back("audioInterrupted"); }));
        connections.push_back(engine.getEvents().on<Mixer::AudioResumed>([this](const Mixer::AudioResumed&, core::EventBus::Event&) { published.emplace_back("audioResumed"); }));
        connections.push_back(engine.getEvents().on<Mixer::AudioRouteChanged>([this](const Mixer::AudioRouteChanged&, core::EventBus::Event&) { published.emplace_back("audioRouteChanged"); }));
    }

    std::vector<std::string> published;
    std::vector<platform::SystemAnswer> answers;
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

// A game that goes on without sound starts its effects and its music as always, so they play unheard and end in their time, while the voices that played when the interruption began wait where they were.
TEST_F(AudioInterruptionTest, VoicesThatStartDuringAnInterruptionPlayUnheard) {
    const Mixer::VoiceId before = mixer.play(makeTone(toFrames(1.0F), 0.25F), {.loop = true});
    peak(toFrames(0.2F));
    mixer.beginInterruption();
    peak(toFrames(0.05F));
    const double held = mixer.getTime(before);

    const Mixer::VoiceId effect = mixer.play(makeTone(toFrames(0.1F), 0.25F));
    const Mixer::VoiceId music = mixer.play(makeTone(toFrames(1.0F), 0.25F), {.loop = true});
    const Mixer::VoiceId paused = mixer.play(makeTone(toFrames(1.0F), 0.25F), {.loop = true});
    mixer.setPaused(paused, true);
    EXPECT_TRUE(mixer.isActive(effect));
    EXPECT_EQ(peak(toFrames(0.3F)), 0.0F);
    mixer.update(0.0F);
    EXPECT_FALSE(mixer.isActive(effect));
    EXPECT_NEAR(mixer.getTime(music), 0.3, 0.01);
    EXPECT_EQ(mixer.getTime(before), held);

    mixer.endInterruption();
    EXPECT_NEAR(settledPeak(256), 0.5F, 0.01F);
    EXPECT_TRUE(mixer.isPaused(paused));
    EXPECT_GT(mixer.getTime(music), 0.3);
    EXPECT_GT(mixer.getTime(before), held);
}

// The effects of the minutes that another app kept the sound are over once it comes back, instead of playing all at once.
TEST_F(AudioInterruptionTest, NoEffectOfALongInterruptionPlaysAtItsEnd) {
    test::EngineFixture fixture;
    Mixer& audio = fixture.engine().getService<Audio>().getMixer();
    const Sound hit = makeTone(toFrames(0.05F), 0.25F);
    fixture.engine().handleEvent({.type = platform::Event::Type::InterruptionBegan});
    fixture.frames(1);
    for (int count = 0; count < 50; ++count) {
        audio.play(hit);
        fixture.frames(10);
    }

    EXPECT_EQ(audio.getVoiceCount(), 0U);
    fixture.engine().handleEvent({.type = platform::Event::Type::InterruptionEnded});
    fixture.frames(1);
    EXPECT_FALSE(audio.isPlaying());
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
    engine.setLifecycle({.halt = core::AppConfig::Lifecycle::Halt::Never});
    listen(engine);
    const Mixer::VoiceId music = audio.play(makeTone(toFrames(4.0F)), {.bus = Mixer::kMusic, .loop = true});
    fixture.frames(2);
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    ASSERT_EQ(engine.getAppState(), core::Engine::AppState::Background);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(5);
    EXPECT_TRUE(audio.isInterrupted());
    const double held = audio.getTime(music);
    fixture.frames(20);
    EXPECT_EQ(audio.getTime(music), held);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    fixture.frames(5);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_GT(audio.getTime(music), held);
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));
}

// The app itself halts in the background, so its output alone tells that the music of a player is heard again after a call.
TEST_F(AudioInterruptionTest, TheOutputPlaysAgainInTheBackgroundOnceACallEnds) {
    HeldOutput output;
    test::EngineFixture fixture({}, nullptr, {.audioOutput = output.getClient()});
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    const auto plays = [&audio] { return audio.getOutputState() == Mixer::OutputState::Running; };
    engine.setBackgroundAudio(true);
    audio.play(makeTone(toFrames(4.0F)), {.bus = Mixer::kMusic, .loop = true});
    ASSERT_TRUE(fixture.frameUntil(plays));
    engine.handleEvent({.type = platform::Event::Type::Suspended});
    fixture.frames(2);
    ASSERT_TRUE(plays());

    output.held = true;
    fixture.frames(30);
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_FALSE(plays());

    output.held = false;
    EXPECT_TRUE(fixture.frameUntil(plays));
    EXPECT_FALSE(audio.isInterrupted());
    std::vector<Mixer::BusStats> buses;
    audio.readBusStats(buses);
    EXPECT_EQ(buses[Mixer::kMusic.value].playing, 1U);
    EXPECT_EQ(engine.getAppState(), core::Engine::AppState::Background);
}

TEST_F(AudioInterruptionTest, PlatformInterruptionsTakeTheSamePath) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    listen(engine);

    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    fixture.frames(1);
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_EQ(engine.getAppState(), core::Engine::AppState::Active);
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    fixture.frames(1);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));

    // The device and the platform often report the same interruption, and it still pauses, resumes and publishes once.
    published.clear();
    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    fixture.frames(1);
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

// Music that the person starts from the notification shade takes the sound for good, so the game under it plays on in silence once the shade closes, and takes the sound back only as it asks for it.
TEST_F(AudioInterruptionTest, ClosingTheShadeLeavesTheSoundWithTheAppThatTookIt) {
    test::FakePlatformAudioSession session;
    session.answers.endInterruption = [](HaylenCallback answer) { platform::ContractAnswers::hold(answer)({.state = platform::SystemAnswer::State::Granted}); };
    test::EngineFixture fixture({}, nullptr, withSession(session));
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    listen(engine);

    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    fixture.frames(1);
    engine.handleEvent({.type = platform::Event::Type::FocusGained});
    fixture.frames(1);
    EXPECT_EQ(engine.getAppState(), core::Engine::AppState::Active);
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted"}));

    ask(engine);
    ASSERT_EQ(answers.size(), 1U);
    EXPECT_EQ(answers.back().state, platform::SystemAnswer::State::Granted);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));

    // The platform tells that the app has the audio focus again after its answer, and another app may take the sound again before the next frame.
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    fixture.frames(1);
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed", "audioInterrupted"}));
}

// The platform may tell the loss and the return of the audio focus before the next frame, and a return without a loss, and the app hears the end of every interruption that it heard begin, and of no other.
TEST_F(AudioInterruptionTest, EveryResumeFollowsItsInterruption) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    listen(engine);
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    fixture.frames(1);
    EXPECT_TRUE(published.empty());

    engine.handleEvent({.type = platform::Event::Type::InterruptionBegan});
    engine.handleEvent({.type = platform::Event::Type::InterruptionEnded});
    fixture.frames(1);
    EXPECT_FALSE(engine.getService<Audio>().getMixer().isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));
}

// The platform tells a loss of the audio focus once, so an app that starts while another app has it hears that from the state that the process keeps.
TEST_F(AudioInterruptionTest, AnAppThatStartsWithoutTheAudioFocusStartsInterrupted) {
    test::EngineFixture fixture;
    platform::Player::postEvent({.type = platform::Event::Type::InterruptionBegan});
    fixture.frames(1);
    ASSERT_TRUE(fixture.engine().getService<Audio>().getMixer().isInterrupted());

    fixture.restart();
    EXPECT_TRUE(fixture.engine().getService<Audio>().getMixer().isInterrupted());
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Active);

    fixture.launch({{"haylen.json", R"({"name": "Guest", "identifier": "com.haylen.app.guest"})"}});
    EXPECT_TRUE(fixture.engine().getService<Audio>().getMixer().isInterrupted());
    platform::Player::postEvent({.type = platform::Event::Type::InterruptionEnded});
    fixture.frames(1);
    EXPECT_FALSE(fixture.engine().getService<Audio>().getMixer().isInterrupted());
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

// An app that plays in the background asks for the sound that another app took for good, as at the play of the controls of the system, and plays on only once the system gives it.
TEST_F(AudioInterruptionTest, AnAppAsksForTheSoundThatAnotherAppTook) {
    test::FakePlatformAudioSession session;
    platform::SystemAnswer system{.state = platform::SystemAnswer::State::Denied, .message = "A call keeps the sound."};
    session.answers.endInterruption = [&system](HaylenCallback answer) { platform::ContractAnswers::hold(answer)(system); };
    test::EngineFixture fixture({}, nullptr, withSession(session));
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    engine.setBackgroundAudio(true);
    listen(engine);
    engine.handleEvent({.type = platform::Event::Type::Suspended});

    ask(engine);
    ASSERT_EQ(answers.size(), 1U);
    EXPECT_EQ(answers.back().state, platform::SystemAnswer::State::Granted);
    EXPECT_EQ(std::ranges::count(session.calls, "endInterruption"), 0);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(1);
    ask(engine);
    ASSERT_EQ(answers.size(), 2U);
    EXPECT_EQ(answers.back().state, platform::SystemAnswer::State::Denied);
    EXPECT_EQ(answers.back().message, "A call keeps the sound.");
    EXPECT_TRUE(audio.isInterrupted());

    system = {.state = platform::SystemAnswer::State::Granted};
    ask(engine);
    ASSERT_EQ(answers.size(), 3U);
    EXPECT_EQ(answers.back().state, platform::SystemAnswer::State::Granted);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));
}

// The asks that wait for the system reach it once and hear its one answer, an interruption that ended meanwhile gives every ask the sound, and an answer that comes after the app stopped reaches nobody.
TEST_F(AudioInterruptionTest, AsksThatWaitForTheSystemShareItsAnswer) {
    test::FakePlatformAudioSession session;
    std::function<void(platform::SystemAnswer)> reply;
    session.answers.endInterruption = [&reply](HaylenCallback answer) { reply = platform::ContractAnswers::hold(answer); };
    auto fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>(), nullptr, withSession(session));
    core::Engine& engine = fixture->engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    listen(engine);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture->frames(1);
    ask(engine);
    ask(engine);
    EXPECT_TRUE(answers.empty());
    EXPECT_EQ(std::ranges::count(session.calls, "endInterruption"), 1);

    reply({.state = platform::SystemAnswer::State::Granted});
    ASSERT_EQ(answers.size(), 2U);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_EQ(published, (std::vector<std::string>{"audioInterrupted", "audioResumed"}));

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture->frames(1);
    ask(engine);
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    fixture->frames(1);
    reply({.state = platform::SystemAnswer::State::Denied, .message = "Another app keeps the sound."});
    ASSERT_EQ(answers.size(), 3U);
    EXPECT_EQ(answers.back().state, platform::SystemAnswer::State::Granted);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture->frames(1);
    ask(engine);
    connections.clear();
    fixture.reset();
    reply({.state = platform::SystemAnswer::State::Granted});
    EXPECT_EQ(answers.size(), 3U);
}

// An app that pauses its voices when it hears the interruption keeps its session until the end, since a session that let go would end the interruption and take the sound back from the other app.
TEST_F(AudioInterruptionTest, TheSessionOfTheAppStaysAsItIsDuringAnInterruption) {
    test::EngineFixture fixture({{"haylen.json", R"({"audio": {"session": "playback"}})"}});
    core::Engine& engine = fixture.engine();
    Mixer& audio = engine.getService<Audio>().getMixer();
    const auto session = engine.getClient<SessionClient>();
    const Mixer::VoiceId music = audio.play(makeTone(toFrames(4.0F)), {.bus = Mixer::kMusic, .loop = true});
    fixture.frames(1);
    ASSERT_TRUE(session.getState().active);

    connections.push_back(engine.getEvents().on<Mixer::AudioInterrupted>([&audio, music](const Mixer::AudioInterrupted&, core::EventBus::Event&) { audio.setPaused(music, true); }));
    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionBegan);
    fixture.frames(3);
    EXPECT_TRUE(audio.isInterrupted());
    EXPECT_TRUE(session.getState().active);

    audio.reportDeviceEvent(Mixer::DeviceEvent::InterruptionEnded);
    fixture.frames(2);
    EXPECT_FALSE(audio.isInterrupted());
    EXPECT_FALSE(session.getState().active);
}

} // namespace haylen::audio
