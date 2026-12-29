#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <numbers>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "MufflePlugin.h"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/EffectClient.hpp"
#include "haylen/audio/EffectsClient.hpp"
#include "haylen/audio/FilterEffect.hpp"
#include "haylen/audio/Limiter.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Variant.hpp"
#include "support/EngineFixture.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::audio {

// Plugins of every language make the effects of the engine through `haylen.audio.Effects`, such as the lowpass that a plugin of C puts on the music behind a menu.
class SoundEffectsServiceTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kSize = 1024;
    static constexpr std::size_t kToneBin = 64;

    [[nodiscard]] Mixer& getMixer() {
        return app.engine().getService<Audio>().getMixer();
    }

    [[nodiscard]] const TestMuffleTable& getMuffle() const {
        return *static_cast<const TestMuffleTable*>(muffle.table);
    }

    // Returns the sentence of a call that fails with the result, or an empty text for one that ends any other way.
    [[nodiscard]] static std::string failureOf(HaylenResult result, const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& failure) {
            return failure.getResult() == result ? failure.what() : std::string();
        }

        return {};
    }

    [[nodiscard]] HaylenHandle make(const std::string& kind, core::Variant values) {
        return effects.create(0, {.kind = kind, .values = std::move(values)});
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-muffle", .entry = &haylen_plugin_c_muffle}}}};
    EffectsClient effects = app.engine().getClient<EffectsClient>();
    HaylenObject muffle = app.engine().findObject(core::Names::intern(TEST_MUFFLE_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(SoundEffectsServiceTest, APluginMakesAnimatesAndRemovesAnEffectOfTheEngine) {
    ASSERT_EQ(getMixer().getBusEffects(Mixer::kMusic).size(), 1U);
    const auto lowpass = std::dynamic_pointer_cast<FilterEffect>(getMixer().getBusEffects(Mixer::kMusic).front());
    ASSERT_NE(lowpass, nullptr);
    EXPECT_EQ(lowpass->getKind(), FilterEffect::Kind::Lowpass);
    EXPECT_FLOAT_EQ(lowpass->getCutoff(), 800.0F);

    // The menu closes: the music clears up while the game is still paused.
    app.engine().setPaused(true);
    ASSERT_EQ(getMuffle().moveTo(muffle.self, 12000.0F, 0.5F, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(15, 1.0 / 60.0);
    EXPECT_GT(lowpass->getCutoff(), 800.0F);
    EXPECT_LT(lowpass->getCutoff(), 12000.0F);
    app.frames(20, 1.0 / 60.0);
    EXPECT_FLOAT_EQ(lowpass->getCutoff(), 12000.0F);

    ASSERT_EQ(getMuffle().takeOff(muffle.self, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_TRUE(getMixer().getBusEffects(Mixer::kMusic).empty());
}

TEST_F(SoundEffectsServiceTest, APluginSetsTheLimiterThatTheEnginePutOnTheMasterBus) {
    const auto limiter = std::dynamic_pointer_cast<Limiter>(getMixer().getBusEffects(Mixer::kMaster).front());
    ASSERT_NE(limiter, nullptr);
    ASSERT_EQ(getMuffle().setCeiling(muffle.self, -6.0F, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_FLOAT_EQ(limiter->getThreshold(), -6.0F);

    EXPECT_EQ(getMuffle().setCeiling(muffle.self, 2.0F, &failure), HAYLEN_RESULT_INVALID);
    EXPECT_FLOAT_EQ(limiter->getThreshold(), -6.0F);
}

TEST_F(SoundEffectsServiceTest, AnAnalyzerWritesTheSpectrumIntoTheMemoryOfThePlugin) {
    const HaylenHandle analyzer = make("analyzer", core::Variant::fromMap({{"size", core::Variant::fromNumber(kSize)}, {"smoothing", core::Variant::fromNumber(0.0)}, {"maxDecibels", core::Variant::fromNumber(0.0)}}));
    Mixer& mixer = getMixer();
    const HaylenHandle bus = app.engine().getClient<MixerClient>().findBus("sfx");
    app.engine().getClient<MixerClient>().addBusEffect(bus, effects.share(analyzer));

    const float frequency = static_cast<float>(kToneBin) * static_cast<float>(mixer.getSampleRate()) / static_cast<float>(kSize);
    std::vector<float> tone(mixer.getSampleRate());
    for (std::size_t frame = 0; frame < tone.size(); ++frame) {
        tone[frame] = 0.5F * std::sin(2.0F * std::numbers::pi_v<float> * frequency * static_cast<float>(frame) / static_cast<float>(mixer.getSampleRate()));
    }

    mixer.play(Sound::fromSamples(tone, 1, mixer.getSampleRate()), {.loop = true});
    app.frames(30, 1.0 / 60.0);

    const varn::dataview::DataView view = varn::dataview::DataView::allocate(kSize / 2 * sizeof(float));
    ASSERT_EQ(effects.readFrequencies(analyzer, view.handle()), kSize / 2);
    const core::FloatBuffer read(view);
    const std::span<const float> levels = read.getValues();
    EXPECT_EQ(static_cast<std::size_t>(std::distance(levels.begin(), std::ranges::max_element(levels))), kToneBin);

    ASSERT_EQ(effects.readWaveform(analyzer, view.handle()), kSize / 2);
    EXPECT_GT(std::ranges::max(levels), 0.1F);
}

TEST_F(SoundEffectsServiceTest, FailsInWordsForWhatItCannotMake) {
    EXPECT_NE(failureOf(HAYLEN_RESULT_INVALID, [&] { static_cast<void>(make("echo", {})); }).find("\"bitcrusher\", not \"echo\"."), std::string::npos);
    EXPECT_NE(failureOf(HAYLEN_RESULT_INVALID, [&] { static_cast<void>(make("lowpass", core::Variant::fromMap({{"gain", core::Variant::fromNumber(3.0)}}))); }).find("options map of the audio effect \"lowpass\" has the unknown key \"gain\". It takes \"cutoff\" or \"q\"."), std::string::npos);
    EXPECT_FALSE(failureOf(HAYLEN_RESULT_INVALID, [&] { static_cast<void>(make("reverb", core::Variant::fromMap({{"wet", core::Variant::fromNumber(2.0)}}))); }).empty());

    const HaylenHandle reverb = make("reverb", {});
    const varn::dataview::DataView view = varn::dataview::DataView::allocate(sizeof(float));
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(effects.readFrequencies(reverb, view.handle())); }), "The audio effect " + std::to_string(reverb) + " measures no sound. Make an effect of the kind \"analyzer\".");
    effects.release(reverb);
    EXPECT_FALSE(failureOf(HAYLEN_RESULT_STALE, [&] { static_cast<void>(effects.getInstance(reverb)); }).empty());
}

} // namespace haylen::audio
