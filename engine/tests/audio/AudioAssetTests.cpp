#include <gtest/gtest.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/plugins/AudioPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

class AudioAssetTest : public MixerFixture {};

TEST_F(AudioAssetTest, LoadsSoundsThroughTheAssetManager) {
    const std::vector<std::uint8_t> wav = test::TestFiles::wav(kRate, 1, makeSignal(480, 1, 0.5F));
    test::EngineFixture fixture({{"content/sfx/hit.wav", std::string(wav.begin(), wav.end())}});
    assets::Manager& assets = fixture.engine().getAssets();

    EXPECT_EQ(assets.getTypeForPath("sfx/hit.wav"), "sound");
    const auto decoded = assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav");
    EXPECT_EQ(assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav", {{"stream", false}}), decoded);
    EXPECT_NE(assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav", {{"stream", true}}), decoded);
    EXPECT_THROW((void)assets.load<std::shared_ptr<haylen::audio::SoundData>>("sound", "sfx/hit.wav", {{"loop", true}}), haylen::assets::LoadError);
    EXPECT_EQ(fixture.engine().getService<haylen::plugins::AudioPlugin>().getMixer().getSampleRate(), 48000U);
}

} // namespace haylen::audio
