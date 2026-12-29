#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>
#include <string>
#include <vector>

#include "audio/AudioOutputFixture.hpp"
#include "audio/Device.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::audio {

class AudioOutputTest : public AudioOutputFixture {};

TEST_F(AudioOutputTest, KeepsTimeWithoutSoundWhileTheSystemRefusesTheOutput) {
    Mixer refused({.device = true, .sampleRate = kRate, .output = testOutput}, jobs);
    EXPECT_TRUE(refused.hasDevice());
    ASSERT_TRUE(settle(refused));
    EXPECT_FALSE(refused.isOutputAvailable());
    ASSERT_EQ(getWarnings().size(), 1U);
    EXPECT_NE(getWarnings().front().find("The test refuses the audio."), std::string::npos);
    std::vector<float> samples(64);
    EXPECT_THROW(refused.render(samples), std::logic_error);

    // Voices move on in real time and end without anyone hearing them.
    const Mixer::VoiceId shot = refused.play(makeTone(toFrames(0.25F)));
    play(refused, 0.2F);
    EXPECT_TRUE(refused.isActive(shot));
    EXPECT_NEAR(refused.getTime(shot), 0.2F, 0.01F);
    play(refused, 0.1F);
    EXPECT_FALSE(refused.isActive(shot));
    EXPECT_EQ(refused.getVoiceCount(), 0U);

    // Music crossfades, and the track it replaces goes once its fade is over.
    refused.playMusic(makeTone(toFrames(2.0F)), {.fade = 0.0F});
    const Mixer::VoiceId night = refused.playMusic(makeTone(toFrames(2.0F), 0.25F), {.fade = 0.5F});
    play(refused, 0.3F);
    EXPECT_EQ(refused.getVoiceCount(), 2U);
    play(refused, 0.3F);
    EXPECT_EQ(refused.getVoiceCount(), 1U);
    EXPECT_TRUE(refused.isActive(night));

    // No time passes while the app is in the background, an interruption pauses the voice once its short fade ended with the block of the mix that it ends in, which is over within the frame, and one that ends while the system still refuses the audio ends all the same.
    const double cursor = refused.getTime(night);
    refused.suspendOutput();
    play(refused, 0.5F);
    EXPECT_DOUBLE_EQ(refused.getTime(night), cursor);
    refused.resumeOutput();
    refused.beginInterruption();
    play(refused, 0.5F);
    const double paused = refused.getTime(night);
    EXPECT_NEAR(paused, cursor, kFrameSeconds);
    refused.endInterruption();
    EXPECT_FALSE(refused.isInterrupted());
    ASSERT_TRUE(settle(refused));
    EXPECT_FALSE(refused.isOutputAvailable());
    play(refused, 0.5F);
    EXPECT_NEAR(refused.getTime(night), paused + 0.5F, 0.01F);
    EXPECT_EQ(getWarnings().size(), 1U);
}

TEST_F(AudioOutputTest, FallsSilentWhenTheOutputFailsAfterItOpened) {
    accepting = true;
    Mixer output({.device = true, .sampleRate = kRate, .output = testOutput}, jobs);
    ASSERT_TRUE(settle(output));
    output.update(kFrameSeconds);
    EXPECT_EQ(output.getOutputState(), Mixer::OutputState::Running);
    EXPECT_TRUE(getWarnings().empty());

    // The platform learns later that it cannot play the output, and the app keeps time without sound, with the reason in its log once.
    failing = true;
    const Mixer::VoiceId shot = output.play(makeTone(toFrames(1.0F)));
    output.update(kFrameSeconds);
    failing = false;
    EXPECT_EQ(output.getOutputState(), Mixer::OutputState::Unavailable);
    EXPECT_FALSE(output.isOutputAvailable());
    ASSERT_EQ(getWarnings().size(), 1U);
    EXPECT_NE(getWarnings().front().find("The test refused the context after the output opened."), std::string::npos);
    EXPECT_TRUE(waitFor([] { return closedDevices == 1; }));
    const double cursor = output.getTime(shot);
    play(output, 0.3F);
    EXPECT_NEAR(output.getTime(shot), cursor + 0.3F, 0.02F);
    EXPECT_EQ(getWarnings().size(), 1U);
}

TEST_F(AudioOutputTest, ReportsTheStateAndTheLatencyOfTheOutput) {
    accepting = true;
    locked = true;
    Mixer output({.device = true, .sampleRate = kRate, .output = testOutput}, jobs);
    ASSERT_TRUE(settle(output));
    EXPECT_EQ(output.getOutputState(), Mixer::OutputState::Locked);
    EXPECT_NEAR(output.getOutputLatency(), 512.0F / static_cast<float>(kRate), 1e-6F);
    locked = false;
    EXPECT_EQ(output.getOutputState(), Mixer::OutputState::Running);
    output.suspendOutput();
    EXPECT_EQ(output.getOutputState(), Mixer::OutputState::Suspended);
    output.resumeOutput();
    EXPECT_EQ(Mixer::outputStateName(output.getOutputState()), "running");
    EXPECT_EQ(mixer.getOutputState(), Mixer::OutputState::Unavailable);
    EXPECT_EQ(mixer.getOutputLatency(), 0.0F);
}

// A window that goes away, such as the scene of an iPhone that the person closed while a station plays, leaves the engine running without it, and the sound goes on as it does in the background.
TEST_F(AudioOutputTest, KeepsPlayingWhenTheWindowGoesAway) {
    accepting = true;
    test::EngineFixture fixture({{"haylen.json", R"({"name": "Haylen Radio", "identifier": "com.haylen.app.radio", "audio": {"session": "playback"}})"}}, nullptr, {.audioOutput = testOutput});
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return !fixture.engine().getService<Audio>().getMixer().isOutputOpening(); }));
    Mixer& radio = fixture.engine().getService<Audio>().getMixer();
    const Mixer::VoiceId voice = radio.play(makeTone(toFrames(5.0F)));

    fixture.engine().handleEvent({.type = platform::Event::Type::WindowDetached});
    fixture.frames(10);
    EXPECT_FALSE(fixture.engine().isWindowAttached());
    EXPECT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Background);
    EXPECT_EQ(radio.getOutputState(), Mixer::OutputState::Running);
    EXPECT_TRUE(radio.isActive(voice));
}

TEST_F(AudioOutputTest, OpensTheOutputOnceTheSystemOffersIt) {
    Mixer recovering({.device = true, .sampleRate = kRate, .output = testOutput}, jobs);
    const Mixer::VoiceId voice = recovering.play(makeTone(toFrames(0.25F)));
    ASSERT_TRUE(settle(recovering));
    play(recovering, 0.1F);

    // Ending an interruption, as the engine does whenever the app becomes active, opens the output, which then plays the voices.
    accepting = true;
    recovering.endInterruption();
    EXPECT_TRUE(recovering.isOutputOpening());
    ASSERT_TRUE(settle(recovering));
    EXPECT_TRUE(recovering.isOutputAvailable());
    play(recovering, 0.5F);
    EXPECT_TRUE(recovering.isActive(voice));
    EXPECT_NEAR(recovering.getTime(voice), 0.1F, 0.01F);

    // An output that played and is refused at the end of an interruption warns again, and the voices go on without it.
    recovering.beginInterruption();
    accepting = false;
    recovering.endInterruption();
    EXPECT_FALSE(recovering.isInterrupted());
    ASSERT_TRUE(settle(recovering));
    EXPECT_FALSE(recovering.isOutputAvailable());
    EXPECT_EQ(getWarnings().size(), 2U);
    EXPECT_EQ(closedDevices, 1);
    play(recovering, 0.2F);
    EXPECT_FALSE(recovering.isActive(voice));
}

TEST_F(AudioOutputTest, KeepsPlayingWhileTheOutputDoesNotAnswer) {
    accepting = true;
    hang();
    const auto before = std::chrono::steady_clock::now();
    Mixer waiting({.device = true, .sampleRate = kRate, .output = testOutput}, jobs);
    EXPECT_LT(std::chrono::steady_clock::now() - before, std::chrono::seconds(1));
    EXPECT_TRUE(waiting.isOutputOpening());
    EXPECT_FALSE(waiting.isOutputAvailable());

    // The frames go on, and the voices move on without sound while the system keeps the opening waiting.
    const Mixer::VoiceId voice = waiting.play(makeTone(toFrames(8.0F)));
    play(waiting, Device::kAnswerSeconds - 0.5F);
    EXPECT_TRUE(getWarnings().empty());
    play(waiting, 1.0F);
    EXPECT_NEAR(waiting.getTime(voice), Device::kAnswerSeconds + 0.5F, 0.02F);
    ASSERT_EQ(getWarnings().size(), 1U);
    EXPECT_NE(getWarnings().front().find("does not answer"), std::string::npos);

    // An interruption that ends meanwhile waits for the same opening, and the warning stays the only one.
    waiting.beginInterruption();
    waiting.endInterruption();
    play(waiting, 1.0F);
    EXPECT_TRUE(waiting.isOutputOpening());
    EXPECT_EQ(getWarnings().size(), 1U);

    // Once the system answers, the next update takes the device, which plays from then on.
    answer();
    ASSERT_TRUE(settle(waiting));
    EXPECT_TRUE(waiting.isOutputAvailable());
    EXPECT_EQ(getLines(core::Log::Level::Info).size(), 1U);
    EXPECT_EQ(getWarnings().size(), 1U);
}

TEST_F(AudioOutputTest, ClosesAnOpeningThatOutlivesItsMixer) {
    accepting = true;
    hang();
    {
        Mixer gone({.device = true, .sampleRate = kRate, .output = testOutput}, jobs);
        EXPECT_TRUE(gone.isOutputOpening());
    }

    // A mixer waits for its output for a moment alone, and the thread that opened the device closes it once the system answers, since no mixer takes it anymore.
    ASSERT_EQ(getWarnings().size(), 1U);
    EXPECT_NE(getWarnings().front().find("did not close the audio output in time"), std::string::npos);
    answer();
    EXPECT_TRUE(waitFor([] { return closedDevices == 1; }));
}

} // namespace haylen::audio
