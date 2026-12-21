#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/ChannelLayout.hpp"
#include "haylen/audio/Filter.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioOutputProvider.hpp"
#include "haylen/platform/AudioPlaybackProvider.hpp"

namespace haylen::audio {

// Mixes to the speakers of surround layouts, with mixers of a layout of their own and mixers that follow an output whose route has six channels until a test moves it to other speakers, which the output counts as a change of its route or, for the first speakers it learns, does not.
class SurroundTest : public MixerFixture {
  protected:
    // A playback that plays the channels of the route of its output, or fewer when the mix asks for fewer, and never reads the mix.
    class SpeakerPlayback final : public platform::AudioPlaybackProvider {
      public:
        SpeakerPlayback(const platform::AudioOutputClient::Request& request, std::uint32_t route) noexcept : format{.sampleRate = request.sampleRate, .channels = request.channels == 0 ? route : std::min(request.channels, route), .periodFrames = 256, .periods = 2} {}

        SpeakerPlayback(const SpeakerPlayback&) = delete;
        SpeakerPlayback& operator=(const SpeakerPlayback&) = delete;

        [[nodiscard]] platform::AudioPlaybackClient::Format getFormat() noexcept override {
            return format;
        }

        void start() noexcept override {}
        void stop() noexcept override {}

        [[nodiscard]] bool isLocked() noexcept override {
            return false;
        }

        [[nodiscard]] std::string_view getFailure() noexcept override {
            return {};
        }

        void release() noexcept override {
            delete this;
        }

      private:
        platform::AudioPlaybackClient::Format format;
    };

    class SpeakerOutput final : public platform::AudioOutputProvider {
      public:
        [[nodiscard]] platform::AudioPlaybackClient open(const platform::AudioOutputClient::Request& request, platform::AudioMixClient) override {
            ++openings;
            auto* playback = new SpeakerPlayback(request, route.load());
            return playback->getClient();
        }

        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return route.load();
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return changes.load();
        }

        std::atomic<std::uint32_t> route = kOutputChannels;
        std::atomic<std::uint32_t> changes = 0;
        std::atomic<int> openings = 0;
    };

    static constexpr std::uint32_t kOutputChannels = 6;
    static constexpr float kSilent = 1.0e-4F;

    // Updates the mixer until the thread that opens its output finished, without letting time pass.
    static void settle(Mixer& target) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while (target.isOutputOpening() && std::chrono::steady_clock::now() < deadline) {
            target.update(0.0F);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        ASSERT_FALSE(target.isOutputOpening());
        target.update(0.0F);
    }

    // Mixes past the first periods and returns the loudest sample of every channel.
    [[nodiscard]] static std::vector<float> measure(Mixer& target) {
        const std::size_t channels = target.getChannels();
        std::vector<float> samples(std::size_t{2048} * channels);
        target.render(samples);
        target.render(samples);
        std::vector<float> loudest(channels, 0.0F);
        for (std::size_t index = 0; index < samples.size(); ++index) {
            loudest[index % channels] = std::max(loudest[index % channels], std::abs(samples[index]));
        }

        return loudest;
    }

    Mixer surround{{.device = false, .sampleRate = kRate, .layout = ChannelLayout::Kind::Surround51, .maxVoices = 8}, jobs};
};

TEST_F(SurroundTest, PansBetweenTheTwoSpeakersAroundTheAzimuthWithConstantPower) {
    const ChannelLayout layout(ChannelLayout::Kind::Surround51);
    std::array<float, 6> gains{};

    layout.pan(0.0F, 0.0F, gains);
    EXPECT_FLOAT_EQ(gains[2], 1.0F);
    EXPECT_FLOAT_EQ(gains[0] + gains[1] + gains[3] + gains[4] + gains[5], 0.0F);

    layout.pan(math::Math::radians(70.0F), 0.0F, gains);
    EXPECT_NEAR(gains[1], gains[5], 1.0e-5F);
    EXPECT_NEAR(gains[1] * gains[1] + gains[5] * gains[5], 1.0F, 1.0e-5F);
    EXPECT_FLOAT_EQ(gains[0] + gains[2] + gains[3] + gains[4], 0.0F);

    layout.pan(math::Math::kPi, 0.0F, gains);
    EXPECT_NEAR(gains[4], std::sqrt(0.5F), 1.0e-5F);
    EXPECT_NEAR(gains[5], std::sqrt(0.5F), 1.0e-5F);

    layout.pan(0.0F, 1.0F, gains);
    for (const unsigned channel : {0U, 1U, 2U, 4U, 5U}) {
        EXPECT_NEAR(gains[channel], std::sqrt(0.2F), 1.0e-5F) << channel;
    }

    EXPECT_FLOAT_EQ(gains[3], 0.0F);
}

TEST_F(SurroundTest, NamesTheLayoutsThatHaveTheirSpeakers) {
    EXPECT_EQ(ChannelLayout(ChannelLayout::Kind::Surround71).getKind(), ChannelLayout::Kind::Surround71);
    EXPECT_EQ(ChannelLayout().getKind(), ChannelLayout::Kind::Stereo);

    const ChannelLayout front({ChannelLayout::Speaker::FrontLeft, ChannelLayout::Speaker::FrontRight, ChannelLayout::Speaker::FrontCenter});
    EXPECT_EQ(front.getKind(), std::nullopt);
    EXPECT_TRUE(front.isSurround());
    EXPECT_THROW(ChannelLayout(std::vector<ChannelLayout::Speaker>{}), std::invalid_argument);
}

TEST_F(SurroundTest, PlacesPositionalVoicesAmongTheSpeakersAndSendsToTheLowFrequencyChannel) {
    const Emitter right{.space = Emitter::Space::World, .position = {4.0F, 0.0F, 0.0F}};
    surround.play(makeTone(toFrames(1.0F)), {.lowFrequencySend = 0.5F, .loop = true, .emitter = right});

    const std::vector<float> loudest = measure(surround);
    EXPECT_GT(loudest[1], kSilent);
    EXPECT_GT(loudest[5], kSilent);
    EXPECT_GT(loudest[3], kSilent);
    EXPECT_LT(loudest[0], kSilent);
    EXPECT_LT(loudest[2], kSilent);
    EXPECT_LT(loudest[4], kSilent);
}

TEST_F(SurroundTest, PlaysVoicesThatAreNotPlacedThroughTheFrontPair) {
    surround.play(makeTone(toFrames(1.0F)), {.loop = true});

    const std::vector<float> loudest = measure(surround);
    EXPECT_NEAR(loudest[0], 0.5F, 1.0e-3F);
    EXPECT_NEAR(loudest[1], 0.5F, 1.0e-3F);
    for (const unsigned channel : {2U, 3U, 4U, 5U}) {
        EXPECT_LT(loudest[channel], kSilent) << channel;
    }
}

TEST_F(SurroundTest, FollowsTheLayoutThatTheOutputReportsWithTheVoicesItPlays) {
    SpeakerOutput output;
    Mixer following({.device = true, .sampleRate = kRate, .layout = std::nullopt, .output = output.getClient()}, jobs);
    EXPECT_EQ(following.getLayout().getKind(), ChannelLayout::Kind::Stereo);

    const Mixer::VoiceId voice = following.play(makeTone(toFrames(1.0F)), {.loop = true, .effects = {std::make_shared<Filter>(Filter::Kind::Lowpass, Filter::Settings{})}});
    const std::shared_ptr<Tap> tap = following.tapMaster(64);
    settle(following);
    EXPECT_EQ(following.getLayout().getKind(), ChannelLayout::Kind::Surround51);
    EXPECT_EQ(following.getChannels(), kOutputChannels);
    EXPECT_TRUE(following.isOutputAvailable());
    EXPECT_TRUE(following.isActive(voice));
    EXPECT_EQ(following.getEffects(voice).size(), 1U);
    EXPECT_FALSE(tap->isOpen());
}

TEST_F(SurroundTest, OpensTheOutputAgainWithoutARouteChangeOnceItLearnsItsFirstSpeakers) {
    SpeakerOutput output;
    output.route = 2;
    Mixer following({.device = true, .sampleRate = kRate, .layout = std::nullopt, .output = output.getClient()}, jobs);
    std::vector<Mixer::DeviceEvent> received;
    const core::ScopedConnection connection(following.deviceEventReceived.connect([&received](Mixer::DeviceEvent event) { received.push_back(event); }));
    settle(following);
    ASSERT_EQ(following.getChannels(), 2U);

    output.route = kOutputChannels;
    following.update(0.0F);
    settle(following);
    EXPECT_EQ(following.getChannels(), kOutputChannels);
    EXPECT_EQ(output.openings.load(), 2);
    EXPECT_TRUE(received.empty());
}

TEST_F(SurroundTest, TellsEveryMoveOfTheRouteAndOpensTheOutputAgainOnOtherSpeakers) {
    SpeakerOutput output;
    Mixer following({.device = true, .sampleRate = kRate, .layout = std::nullopt, .output = output.getClient()}, jobs);
    std::vector<Mixer::DeviceEvent> received;
    const core::ScopedConnection connection(following.deviceEventReceived.connect([&received](Mixer::DeviceEvent event) { received.push_back(event); }));
    settle(following);
    ASSERT_EQ(following.getChannels(), kOutputChannels);

    output.route = 8;
    output.changes = 1;
    following.update(0.0F);
    settle(following);
    EXPECT_EQ(following.getLayout().getKind(), ChannelLayout::Kind::Surround71);
    EXPECT_EQ(output.openings.load(), 2);
    EXPECT_EQ(received, std::vector<Mixer::DeviceEvent>{Mixer::DeviceEvent::RouteChanged});

    // Headphones of as many channels as the speakers before them move the route without other channels to play.
    output.changes = 2;
    following.update(0.0F);
    settle(following);
    EXPECT_EQ(following.getLayout().getKind(), ChannelLayout::Kind::Surround71);
    EXPECT_EQ(output.openings.load(), 2);
    EXPECT_EQ(received.size(), 2U);

    output.route = 4;
    output.changes = 3;
    following.update(0.0F);
    settle(following);
    EXPECT_EQ(following.getLayout().getKind(), ChannelLayout::Kind::Quad);
    EXPECT_EQ(output.openings.load(), 3);
    EXPECT_EQ(received.size(), 3U);
}

TEST_F(SurroundTest, KeepsTheOutputOfAStereoMixWhileItsRouteGainsSpeakers) {
    SpeakerOutput output;
    Mixer stereo({.device = true, .sampleRate = kRate, .layout = ChannelLayout::Kind::Stereo, .output = output.getClient()}, jobs);
    settle(stereo);

    output.route = 8;
    stereo.update(0.0F);
    settle(stereo);
    EXPECT_EQ(output.openings.load(), 1);
    EXPECT_EQ(stereo.getChannels(), 2U);
}

} // namespace haylen::audio
