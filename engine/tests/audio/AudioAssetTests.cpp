#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EngineHolds.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/platform/Event.hpp"
#include "runtime/Player.hpp"
#include "runtime/Process.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

class AudioAssetTest : public MixerFixture {
  protected:
    using SoundHandle = assets::Handle<std::shared_ptr<SoundData>>;

    // How long a load may take, and how long a test watches one that waits, which a load of so small a file never takes.
    static constexpr std::chrono::seconds kLoadTimeout{20};
    static constexpr std::chrono::milliseconds kHeldTime{300};
};

TEST_F(AudioAssetTest, LoadsSoundsThroughTheAssetManager) {
    const std::vector<std::uint8_t> wav = test::TestFiles::wav(kRate, 1, makeSignal(480, 1, 0.5F));
    test::EngineFixture fixture({{"content/sfx/hit.wav", std::string(wav.begin(), wav.end())}});
    assets::Manager& assets = fixture.engine().getAssets();

    EXPECT_EQ(assets.getTypeForPath("sfx/hit.wav"), "sound");
    const auto decoded = assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav");
    EXPECT_EQ(assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav", {{"stream", false}}), decoded);
    EXPECT_NE(assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav", {{"stream", true}}), decoded);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav", {{"loop", true}})), haylen::assets::LoadError);
    EXPECT_EQ(fixture.engine().getService<Audio>().getMixer().getSampleRate(), 48000U);
}

// A car starts an app whose window never opens, and its music loads and plays there with the app itself halted. An app that did not declare to the system that it plays there, or turned it off, stands still, and its loads finish once it comes back.
TEST_F(AudioAssetTest, LoadsFinishWithoutAWindowOnlyInAnAppThatPlaysThere) {
    const std::vector<std::uint8_t> wav = test::TestFiles::wav(kRate, 1, makeSignal(kRate, 1, 0.5F));
    test::EngineFixture fixture({{"content/music/road.wav", std::string(wav.begin(), wav.end())}, {"content/music/bridge.wav", std::string(wav.begin(), wav.end())}});
    core::LifetimeSource car;
    platform::Process::getCurrent().getKernel().getEngineHolds().hold("car", car.getLifetime());
    platform::Player::handleEvent({.type = platform::Event::Type::WindowDetached});
    fixture.restart();
    ASSERT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Background);
    ASSERT_TRUE(fixture.engine().isHalted());

    for (const bool streams : {false, true}) {
        const SoundHandle track = fixture.engine().getAssets().loadAsync<std::shared_ptr<SoundData>>("sound", "music/road.wav", {.options = {{"stream", streams}}});
        ASSERT_TRUE(fixture.frameUntil([&track] { return track.getState() == assets::LoadState::Ready; }, kLoadTimeout));
        Mixer& playing = fixture.engine().getService<Audio>().getMixer();
        const Mixer::VoiceId voice = playing.play(Sound(track.get()), {.bus = Mixer::kMusic, .loop = true});
        fixture.frames(2);
        EXPECT_TRUE(playing.isPlaying());
        playing.stop(voice);
    }

    fixture.engine().setBackgroundAudio(false);
    const SoundHandle silent = fixture.engine().getAssets().loadAsync<std::shared_ptr<SoundData>>("sound", "music/bridge.wav");
    EXPECT_FALSE(fixture.frameUntil([&silent] { return silent.getState() == assets::LoadState::Ready; }, kHeldTime));

    fixture.device().setBackgroundAudioDeclared(false);
    fixture.restart();
    ASSERT_EQ(fixture.engine().getAppState(), core::Engine::AppState::Background);
    const SoundHandle held = fixture.engine().getAssets().loadAsync<std::shared_ptr<SoundData>>("sound", "music/road.wav");
    EXPECT_FALSE(fixture.frameUntil([&held] { return held.getState() == assets::LoadState::Ready; }, kHeldTime));
    platform::Player::handleEvent({.type = platform::Event::Type::WindowAttached});
    EXPECT_TRUE(fixture.frameUntil([&held] { return held.getState() == assets::LoadState::Ready; }, kLoadTimeout));
}

} // namespace haylen::audio
