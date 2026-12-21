#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <thread>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/platform/AudioMixClient.hpp"
#include "haylen/platform/AudioOutputProvider.hpp"
#include "haylen/platform/AudioPlaybackProvider.hpp"

namespace haylen::audio {

// Reads the mix in the format of an output that plays mono at another rate, whenever the test asks, as a port that plays from its own loop does.
class FormattedOutputTest : public MixerFixture {
  protected:
    class FormattedPlayback final : public platform::AudioPlaybackProvider {
      public:
        explicit FormattedPlayback(platform::AudioMixClient source) noexcept : mix(source) {}

        FormattedPlayback(const FormattedPlayback&) = delete;
        FormattedPlayback& operator=(const FormattedPlayback&) = delete;

        [[nodiscard]] platform::AudioPlaybackClient::Format getFormat() noexcept override {
            return {.sampleRate = 44100, .channels = 1, .periodFrames = 441, .periods = 4};
        }

        void start() noexcept override {
            started = true;
        }

        void stop() noexcept override {
            started = false;
        }

        [[nodiscard]] bool isLocked() noexcept override {
            return false;
        }

        [[nodiscard]] std::string_view getFailure() noexcept override {
            return {};
        }

        void release() noexcept override {
            delete this;
        }

        platform::AudioMixClient mix;
        bool started = false;
    };

    class FormattedOutput final : public platform::AudioOutputProvider {
      public:
        [[nodiscard]] platform::AudioPlaybackClient open(const platform::AudioOutputClient::Request& request, platform::AudioMixClient mix) override {
            EXPECT_EQ(request.sampleRate, kRate);
            EXPECT_EQ(request.channels, 2U);
            playback = new FormattedPlayback(mix);
            return playback->getClient();
        }

        // The output plays one channel, whatever the mix asks for.
        [[nodiscard]] std::uint32_t getRouteChannels() noexcept override {
            return 1;
        }

        [[nodiscard]] std::uint32_t getRouteChanges() noexcept override {
            return 0;
        }

        FormattedPlayback* playback = nullptr;
    };

    FormattedOutput output;
};

TEST_F(FormattedOutputTest, PlaysTheMixInTheFormatOfTheOutput) {
    Mixer formatted({.device = true, .sampleRate = kRate, .output = output.getClient()}, jobs);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (formatted.isOutputOpening() && std::chrono::steady_clock::now() < deadline) {
        formatted.update(0.0F);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    ASSERT_TRUE(formatted.isOutputAvailable());
    ASSERT_NE(output.playback, nullptr);
    EXPECT_TRUE(output.playback->started);
    EXPECT_NEAR(formatted.getOutputLatency(), 0.04F, 1e-6F);

    // The output reads one sample for each frame of its own format, which the mixer converts the tone to.
    formatted.play(makeTone(toFrames(1.0F)));
    const std::span<const std::byte> mixed = output.playback->mix.render(441);
    ASSERT_EQ(mixed.size(), 441 * sizeof(float));
    std::vector<float> samples(441);
    std::memcpy(samples.data(), mixed.data(), mixed.size());
    EXPECT_GT(*std::ranges::max_element(samples), 0.1F);

    // A playback that asks for more than its period gets one period, which is all the mix keeps room for.
    EXPECT_EQ(output.playback->mix.render(4410).size(), 441 * sizeof(float));
}

} // namespace haylen::audio
