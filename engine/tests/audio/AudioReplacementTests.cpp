#include <gtest/gtest.h>

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/debug/Stats.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::audio {

// The app chooses the audio of a plugin over the audio plugin of the engine, as an app that mixes through another audio library does.
class AudioReplacementTest : public ::testing::Test {
  protected:
    // An audio whose mixer keeps time without a device.
    class SilentAudio final : public core::Plugin, public Audio {
      public:
        static constexpr std::string_view kId = "test.silent-audio";

        void define(core::PluginDefinition& definition) override {
            definition.setId(kId);
            definition.setName("Silent audio");
            definition.provide(static_cast<Audio&>(*this));
        }

        void start(core::Engine& engine) override {
            mixer = std::make_unique<Mixer>(Mixer::Setup{.device = false, .keepsTime = true}, engine.getJobs());
        }

        void stop(core::Engine&) override {
            mixer.reset();
        }

        [[nodiscard]] Mixer& getMixer() override {
            return *mixer;
        }

        void setBackground(core::Engine& engine, bool value) override {
            engine.setBackgroundAudio(value);
        }

      private:
        std::unique_ptr<Mixer> mixer;
    };

    // clang-format off
    AudioReplacementTest() : fixture({}, std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) {
        set.add(std::make_unique<SilentAudio>());
        set.choose(Audio::kService, SilentAudio::kId);
    })) {}
    // clang-format on

    test::EngineFixture fixture;
};

// Every part of the engine plays through the mixer of the chosen audio, which the statistics of the app count.
TEST_F(AudioReplacementTest, PlaysThroughTheMixerOfTheAudioThatTheAppChooses) {
    core::Engine& engine = fixture.engine();
    Audio& audio = engine.getService<Audio>();
    ASSERT_NE(dynamic_cast<SilentAudio*>(&audio), nullptr);

    const std::vector<float> samples(480, 0.25F);
    static_cast<void>(audio.getMixer().play(Sound::fromSamples(samples, 1, 48000), {.loop = true}));
    fixture.frames(2);
    EXPECT_EQ(debug::Stats::capture(engine, debug::Counters{}).counts.voices, 1U);
}

} // namespace haylen::audio
