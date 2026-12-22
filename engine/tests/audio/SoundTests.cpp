#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Json.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

class SoundTest : public MixerFixture {};

TEST_F(SoundTest, DecodesAndStreamsAudioFiles) {
    const std::vector<std::uint8_t> file = test::TestFiles::wav(22050, 2, makeSignal(2205, 2, 0.25F));

    const Sound decoded = decode(file);
    EXPECT_TRUE(decoded.isValid());
    EXPECT_FALSE(decoded.isStreamed());
    EXPECT_EQ(decoded.getChannels(), 2U);
    EXPECT_EQ(decoded.getSampleRate(), 22050U);
    EXPECT_EQ(decoded.getFrameCount(), 2205U);
    EXPECT_NEAR(decoded.getDuration(), 0.1F, 0.0001F);

    const Sound streamed = stream(makeReader(file));
    EXPECT_TRUE(streamed.isStreamed());
    EXPECT_EQ(streamed.getFrameCount(), 2205U);
    EXPECT_NE(streamed, decoded);

    const Sound empty;
    EXPECT_FALSE(empty.isValid());
    EXPECT_EQ(empty.getDuration(), 0.0F);
    EXPECT_EQ(empty.getChannels(), 0U);
    EXPECT_THROW(static_cast<void>(decode(test::TestFiles::bytes("not audio"))), std::runtime_error);
    EXPECT_THROW(static_cast<void>(stream(makeReader({}))), std::runtime_error);
    EXPECT_THROW(static_cast<void>(stream(nullptr)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(decode(test::TestFiles::wav(kRate, 1, {}))), std::runtime_error);
}

TEST_F(SoundTest, MakesSoundsFromRawSamples) {
    const Sound floats = Sound::fromSamples(std::vector<float>{0.5F, -0.5F, 0.25F, -0.25F}, 2, 24000);
    EXPECT_FALSE(floats.isStreamed());
    EXPECT_EQ(floats.getChannels(), 2U);
    EXPECT_EQ(floats.getSampleRate(), 24000U);
    EXPECT_EQ(floats.getFrameCount(), 2U);
    EXPECT_EQ(floats.getData()->getContent()->samples, (std::vector<float>{0.5F, -0.5F, 0.25F, -0.25F}));

    const Sound shorts = Sound::fromSamples(std::vector<std::int16_t>{16384, -32768, 0}, 1, 8000);
    EXPECT_EQ(shorts.getData()->getContent()->samples, (std::vector<float>{0.5F, -1.0F, 0.0F}));
    EXPECT_NEAR(shorts.getDuration(), 3.0F / 8000.0F, 1e-7F);

    EXPECT_THROW(static_cast<void>(Sound::fromSamples(std::vector<float>{0.5F, 0.5F, 0.5F}, 2, 8000)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Sound::fromSamples(std::vector<float>{0.5F}, 1, 0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Sound::fromSamples(std::vector<float>{}, 1, 8000)), std::runtime_error);
}

TEST_F(SoundTest, ReadsTheSessionFromHaylenJson) {
    const core::AppConfig config = core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"session": "playback", "mixWithOthers": true}})"));
    EXPECT_EQ(config.audioSession.category, Session::Category::Playback);
    EXPECT_TRUE(config.audioSession.mixWithOthers);
    EXPECT_EQ(config.toJson().at("audio"), core::Json::parse(R"({"session": "playback", "mixWithOthers": true, "latency": "balanced", "limiter": true, "channels": "auto"})"));
    const core::AppConfig output = core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"latency": "powerSaving", "limiter": false}})"));
    EXPECT_EQ(output.audioOutput.latency, OutputSettings::Latency::PowerSaving);
    EXPECT_FALSE(output.audioOutput.limiter);
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"latency": "fast"}})"))), std::invalid_argument);
    EXPECT_EQ(config.audioOutput.channels, std::nullopt);
    const core::AppConfig surround = core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"channels": "surround71"}})"));
    EXPECT_EQ(surround.audioOutput.channels, ChannelLayout::Kind::Surround71);
    EXPECT_EQ(surround.toJson().at("audio").at("channels"), "surround71");
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"channels": "atmos"}})"))), std::invalid_argument);
    EXPECT_EQ(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"session": "soloAmbient"}})")).toJson().at("audio").at("session"), "soloAmbient");
    EXPECT_EQ(core::AppConfig{}.audioSession.category, Session::Category::Ambient);

    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"session": "record"}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"session": ""}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"focus": true}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"mixWithOthers": true}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"audio": {"background": true}})"))), std::invalid_argument);
}

} // namespace haylen::audio
