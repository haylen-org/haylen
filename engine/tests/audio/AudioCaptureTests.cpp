#include <gtest/gtest.h>
#include <miniaudio.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/ReaderSource.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Capture.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/InputProvider.hpp"
#include "haylen/audio/RecordingProvider.hpp"
#include "haylen/audio/SessionClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/platform/AudioStream.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

// A microphone of a plugin that records mono at 16000 Hz, refuses while the person has not granted it and hands the test the sink it writes into, as the thread of a microphone does.
class AudioCaptureTest : public ::testing::Test {
  protected:
    // The recording of the microphone, which the thread of the microphone would write from.
    class Recording final : public RecordingProvider {
      public:
        [[nodiscard]] RecordingClient::Format getFormat() noexcept override {
            return {.sampleRate = 16000, .channels = 1};
        }

        void start() noexcept override {
            started = true;
        }

        void stop() noexcept override {
            started = false;
        }

        [[nodiscard]] RecordingClient::Failure getFailure() noexcept override {
            return failure;
        }

        void release() noexcept override {
            released = true;
        }

        RecordingClient::Failure failure{};
        bool started = false;
        bool released = false;
    };

    class Microphone final : public core::Plugin, public InputProvider {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.microphone");
            definition.setName("Microphone");
            definition.provide(InputClient::kName, getObject());
        }

        [[nodiscard]] RecordingClient open(const InputClient::Request& request, SinkClient value) override {
            if (!granted) {
                throw core::ContractError(HAYLEN_RESULT_DENIED, "The person has not granted the microphone.");
            }

            processing = request.processing;
            sink = value;
            return recording.getClient();
        }

        bool granted = false;
        InputClient::Processing processing = InputClient::Processing::None;
        SinkClient sink;
        Recording recording;
    };

    // clang-format off
    AudioCaptureTest() : fixture({}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        auto added = std::make_unique<Microphone>();
        microphone = added.get();
        set.add(std::move(added));
    })) {}
    // clang-format on

    Microphone* microphone = nullptr;
    test::EngineFixture fixture;
};

// The capture asks the session to record as a call while it processes the voice, takes what the microphone writes, reports samples that are no whole frames and closes with its owner.
TEST_F(AudioCaptureTest, RecordsTheInputOfAPluginWhileItsOwnerLives) {
    core::Engine& engine = fixture.engine();
    const auto session = engine.getClient<SessionClient>();
    core::LifetimeSource owner;

    try {
        static_cast<void>(Capture::open(engine, {}, owner.getLifetime()));
        ADD_FAILURE() << "A microphone that the person did not grant opened.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_DENIED);
    }

    EXPECT_FALSE(session.getState().active);
    EXPECT_THROW(static_cast<void>(Capture::open(engine, {.seconds = 0.0F}, owner.getLifetime())), std::invalid_argument);

    microphone->granted = true;
    const std::shared_ptr<Capture> capture = Capture::open(engine, {.processing = Capture::Processing::Voice}, owner.getLifetime());
    ASSERT_TRUE(microphone->recording.started);
    EXPECT_EQ(microphone->processing, InputClient::Processing::Voice);
    EXPECT_EQ(capture->getStream()->getSampleRate(), 16000U);
    EXPECT_EQ(capture->getStream()->getChannels(), 1U);
    EXPECT_TRUE(session.getState().record);
    EXPECT_TRUE(session.getState().voice);
    EXPECT_FALSE(session.getState().mixWithOthers);

    const std::array<float, 160> samples{};
    EXPECT_EQ(microphone->sink.write(std::as_bytes(std::span(samples))), 160U);
    EXPECT_EQ(capture->getStream()->getBufferedFrames(), 160U);
    EXPECT_FALSE(capture->getFailure().has_value());
    microphone->recording.failure = {.code = "denied", .message = "The person took the microphone back."};
    EXPECT_EQ(capture->getFailure().value().code, "denied");
    microphone->recording.failure = {};
    EXPECT_EQ(microphone->sink.write(std::as_bytes(std::span(samples)).first(6)), 0U);
    EXPECT_TRUE(capture->getFailure().has_value());

    const core::Lifetime ended = owner.getLifetime();
    owner.end();
    EXPECT_FALSE(capture->isOpen());
    EXPECT_FALSE(microphone->recording.started);
    EXPECT_TRUE(microphone->recording.released);
    EXPECT_FALSE(session.getState().active);
    EXPECT_EQ(capture->getStream()->getBufferedFrames(), 160U);

    // A scene that ended while the person answered the prompt of the microphone records nothing.
    EXPECT_FALSE(Capture::open(engine, {}, ended)->isOpen());
    EXPECT_FALSE(microphone->recording.started);
    EXPECT_FALSE(session.getState().active);
}

// One such sample would stay in a filter or a reverb of the bus until the app ends, so no way into the mix takes it, and each one says so.
TEST_F(AudioCaptureTest, RefusesASampleThatIsNotFiniteOnEveryWayIntoTheMix) {
    core::Engine& engine = fixture.engine();
    const auto& decoders = engine.getService<Decoders>();
    core::LifetimeSource owner;
    microphone->granted = true;
    const std::shared_ptr<Capture> capture = Capture::open(engine, {}, owner.getLifetime());

    platform::AudioStream live(16000, 1, platform::AudioStream::Format::Float32, 16);
    const auto openFile = [](const std::vector<float>& samples) { return std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(test::TestFiles::floatWav(16000, 1, samples))); };

    struct Way {
        const char* name;
        std::function<void(const std::vector<float>&)> enter;
        const char* sentence;
    };
    // clang-format off
    const std::array<Way, 5> ways{{
        {.name = "decoded file", .enter = [&](const std::vector<float>& samples) { static_cast<void>(Sound::decode(decoders, openFile(samples), "audio/wind.wav")); }, .sentence = "The sound \"audio/wind.wav\" holds a sample that is not a finite number"},
        {.name = "raw samples", .enter = [&](const std::vector<float>& samples) { static_cast<void>(Sound::fromSamples(samples, 1, 16000)); }, .sentence = "The sound holds a sample that is not a finite number"},
        {.name = "streamed file", .enter = [&](const std::vector<float>& samples) {
            ReaderSource voice(*Sound::stream(decoders, openFile(samples), "audio/wind.wav").getData()->getContent());
            voice.takeFill()();

            std::array<float, 8> heard{};
            ma_uint64 played = 0;
            ma_data_source_read_pcm_frames(voice.get(), heard.data(), heard.size(), &played);
            if (const std::string* failure = voice.findFailure()) {
                EXPECT_EQ(played, 0U);
                throw std::runtime_error(*failure);
            }

            EXPECT_EQ(heard[1], -2.0F);
        }, .sentence = "The sound \"audio/wind.wav\" holds a sample that is not a finite number"},
        {.name = "live stream", .enter = [&](const std::vector<float>& samples) { static_cast<void>(live.push(samples)); }, .sentence = "The samples of an audio stream must be finite numbers"},
        {.name = "recording", .enter = [&](const std::vector<float>& samples) {
            if (microphone->sink.write(std::as_bytes(std::span(samples))) == 0) {
                throw std::runtime_error(capture->getFailure().value().message);
            }
        }, .sentence = "The audio input wrote samples that are not finite numbers"},
    }};
    // clang-format on

    for (const Way& way : ways) {
        SCOPED_TRACE(way.name);
        EXPECT_NO_THROW(way.enter({0.5F, -2.0F, 0.0F}));
        for (const float wrong : {std::numeric_limits<float>::quiet_NaN(), -std::numeric_limits<float>::infinity()}) {
            try {
                way.enter({0.5F, wrong, 0.0F});
                ADD_FAILURE() << "The sample " << wrong << " entered.";
            } catch (const std::exception& failure) {
                EXPECT_TRUE(std::string_view(failure.what()).starts_with(way.sentence)) << failure.what();
            }
        }
    }

    EXPECT_EQ(live.getBufferedFrames(), 3U);
    EXPECT_EQ(capture->getStream()->getBufferedFrames(), 3U);
}

} // namespace haylen::audio
