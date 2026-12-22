#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <span>
#include <string_view>

#include "haylen/audio/Capture.hpp"
#include "haylen/audio/InputProvider.hpp"
#include "haylen/audio/RecordingProvider.hpp"
#include "haylen/audio/SessionClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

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

        [[nodiscard]] std::string_view getFailure() noexcept override {
            return {};
        }

        void release() noexcept override {
            released = true;
        }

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
    EXPECT_TRUE(capture->getFailure().empty());
    EXPECT_EQ(microphone->sink.write(std::as_bytes(std::span(samples)).first(6)), 0U);
    EXPECT_FALSE(capture->getFailure().empty());

    owner.end();
    EXPECT_FALSE(capture->isOpen());
    EXPECT_FALSE(microphone->recording.started);
    EXPECT_TRUE(microphone->recording.released);
    EXPECT_FALSE(session.getState().active);
    EXPECT_EQ(capture->getStream()->getBufferedFrames(), 160U);
}

} // namespace haylen::audio
