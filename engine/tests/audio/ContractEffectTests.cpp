#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "audio/ContractEffect.hpp"
#include "audio/LentEffect.hpp"
#include "audio/MixerFixture.hpp"
#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/EffectProvider.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::audio {

// The mixer processes the effects of plugins of any language through `haylen.audio.Effect` on the audio thread without allocating, and an effect of the engine crosses the contract both ways, as a script that adds a reverb to the mixer of a plugin does.
class ContractEffectTest : public MixerFixture {
  protected:
    // An effect of a plugin that scales its input, or that answers one frame fewer than it received.
    class Scaling final : public EffectProvider {
      public:
        explicit Scaling(float value, bool shortened = false) noexcept : scale(value), answersShort(shortened) {}

        void prepare(const EffectClient::Format& format) override {
            channels = format.channels;
            output.assign(static_cast<std::size_t>(format.maxFrames) * format.channels, 0.0F);
        }

        [[nodiscard]] std::span<const std::byte> process(std::span<const std::byte> input, std::uint32_t frames) noexcept override {
            const std::span<const float> samples(reinterpret_cast<const float*>(input.data()), input.size() / sizeof(float));
            for (std::size_t index = 0; index < samples.size(); ++index) {
                output[index] = samples[index] * scale;
            }

            const std::uint32_t answered = answersShort ? frames - 1 : frames;
            return std::as_bytes(std::span<const float>(output.data(), static_cast<std::size_t>(answered) * channels));
        }

        [[nodiscard]] float getTail() noexcept override {
            return 0.0F;
        }

        void release() noexcept override {
            released = true;
        }

        bool released = false;

      private:
        float scale;
        bool answersShort;
        std::uint32_t channels = 0;
        std::vector<float> output;
    };

    // Plays a sine of 5 kilohertz through the effect and returns its loudest sample once the voice settled, measured in a block that must allocate nothing.
    float measure(const std::shared_ptr<Effect>& effect) {
        const Mixer::VoiceId voice = mixer.play(makeSine(5000.0F), {.loop = true, .effects = {effect}});
        peak(toFrames(0.05F));

        std::vector<float> block(1024 * mixer.getChannels());
        std::size_t allocations = 0;
        {
            const test::AllocationTracker tracker;
            mixer.render(block);
            allocations = tracker.getAllocations();
        }

        EXPECT_EQ(allocations, 0U);
        mixer.stop(voice);
        peak(toFrames(Mixer::kDeclickSeconds) + 1024);
        mixer.update(0.0F);

        float loudest = 0.0F;
        for (const float sample : block) {
            loudest = std::max(loudest, std::abs(sample));
        }

        return loudest;
    }
};

TEST_F(ContractEffectTest, ProcessesAnEffectOfAPluginInTheMixWithoutAllocating) {
    Scaling unchanged(1.0F);
    const float plain = measure(std::make_shared<ContractEffect>(unchanged.getClient()));
    ASSERT_GT(plain, 0.1F);

    Scaling halving(0.5F);
    {
        const auto effect = std::make_shared<ContractEffect>(halving.getClient());
        EXPECT_NEAR(measure(effect), plain * 0.5F, 0.01F);
        EXPECT_FALSE(effect->takeWrongBlock());
    }

    EXPECT_TRUE(halving.released);
}

TEST_F(ContractEffectTest, TakesAnEffectOfTheEngineAcrossTheContractBothWays) {
    const auto lowpass = std::make_shared<FilterEffect>(FilterEffect::Kind::Lowpass, FilterEffect::Settings{.cutoff = 500.0F});
    const EffectClient lent = LentEffect::lend(lowpass);
    EXPECT_EQ(LentEffect::find(lent), lowpass);

    Scaling unchanged(1.0F);
    const float plain = measure(std::make_shared<ContractEffect>(unchanged.getClient()));
    const float filtered = measure(std::make_shared<ContractEffect>(lent));
    EXPECT_LT(filtered, plain * 0.1F);
}

TEST_F(ContractEffectTest, SilencesABlockOfAnotherSizeAndTellsTheFrameThreadOnce) {
    Scaling shortened(1.0F, true);
    const auto effect = std::make_shared<ContractEffect>(shortened.getClient());
    EXPECT_EQ(measure(effect), 0.0F);
    EXPECT_TRUE(effect->takeWrongBlock());
    EXPECT_FALSE(effect->takeWrongBlock());
}

} // namespace haylen::audio
