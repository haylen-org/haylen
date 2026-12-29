#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

// A UI whose interactions play through buses of their own, so each bus counts the voices of one interaction. The sounds load before the test goes on, since the library of the UI finds them in the cache of the assets.
class ThemeSoundTest : public ::testing::Test, public test::UiFixture {
  protected:
    static constexpr std::uint32_t kRate = 48000;

    ThemeSoundTest() : UiFixture(makeFiles()) {
        for (const char* path : {"ui/long.wav", "ui/short.wav"}) {
            held.push_back(getEngine().getAssets().load<std::shared_ptr<audio::SoundData>>("sound", path));
        }

        audio::Mixer& mixer = getEngine().getService<audio::Audio>().getMixer();
        mixer.addBus("press", {.parent = audio::Mixer::kUi});
        mixer.addBus("other", {.parent = audio::Mixer::kUi});
    }

    // A WAV file of a steady tone that lasts the frames.
    [[nodiscard]] static std::vector<std::uint8_t> makeTone(std::size_t frames) {
        return test::TestFiles::wav(kRate, 1, std::vector<float>(frames, 0.25F));
    }

    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> longTone = makeTone(kRate * 2);
        const std::vector<std::uint8_t> shortTone = makeTone(kRate / 10);
        return {{"content/ui/long.wav", std::string(longTone.begin(), longTone.end())}, {"content/ui/short.wav", std::string(shortTone.begin(), shortTone.end())}, {"content/ui/broken.wav", "not audio"}};
    }

    // Adds a theme with these sounds and switches to it, and gives the sounds the frames they take to arrive.
    void useSounds(const std::string& sounds) {
        const core::Json document{{"name", "sounding"}, {"sounds", core::Json::parse(sounds)}};
        getUi().addTheme(getEngine(), core::JsonReader(document, "theme.json"));
        getUi().setTheme("sounding");
        frames(2);
    }

    [[nodiscard]] std::size_t playing(std::string_view bus) {
        std::vector<audio::Mixer::BusStats> buses;
        getEngine().getService<audio::Audio>().getMixer().readBusStats(buses);
        for (const audio::Mixer::BusStats& stats : buses) {
            if (stats.name == bus) {
                return stats.playing;
            }
        }

        ADD_FAILURE() << "No bus is named " << bus << ".";
        return 0;
    }

    // Lets every voice of the short sound end.
    void settle() {
        frames(20);
    }

  private:
    std::vector<std::shared_ptr<audio::SoundData>> held;
};

TEST_F(ThemeSoundTest, CutsTheLastSoundOfAnInteractionAndSkipsPlaysWithinItsInterval) {
    useSounds(R"({"press": {"sound": "ui/long.wav", "bus": "press", "interval": 0}})");
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "a", "text": "A"},
        {"kind": "button", "id": "b", "text": "B"},
        {"kind": "button", "id": "slow", "text": "Slow", "style": {"sounds": {"press": {"sound": "ui/short.wav", "bus": "other", "interval": 10}}}}
    ]})");
    // clang-format on

    // A press sooner than the interval of its sound after the last press plays nothing.
    click(*gui, "slow");
    EXPECT_EQ(playing("other"), 1U);
    settle();
    EXPECT_EQ(playing("other"), 0U);
    click(*gui, "slow");
    EXPECT_EQ(playing("other"), 0U);

    // A press cuts the long sound of the press before it, so presses never pile up.
    click(*gui, "a");
    click(*gui, "b");
    click(*gui, "a");
    EXPECT_EQ(playing("press"), 1U);
}

TEST_F(ThemeSoundTest, StylesReplaceOrSilenceTheSoundsOfTheirNodes) {
    useSounds(R"({"press": {"sound": "ui/short.wav", "bus": "press"}})");
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [
        {"kind": "button", "id": "plain", "text": "Plain"},
        {"kind": "button", "id": "quiet", "text": "Quiet", "style": {"sounds": {"press": false}}},
        {"kind": "row", "style": {"sounds": {"press": {"sound": "ui/short.wav", "bus": "other"}}}, "children": [{"kind": "button", "id": "inner", "text": "Inner"}]}
    ]})");
    // clang-format on
    frames(2);

    click(*gui, "plain");
    EXPECT_EQ(playing("press"), 1U);
    settle();
    click(*gui, "quiet");
    EXPECT_EQ(playing("press"), 0U);
    EXPECT_EQ(playing("other"), 0U);
    click(*gui, "inner");
    EXPECT_EQ(playing("other"), 1U);
    EXPECT_EQ(playing("press"), 0U);
}

TEST_F(ThemeSoundTest, PlaysTheNewSoundOfAChangedFile) {
    useSounds(R"({"press": {"sound": "ui/short.wav", "bus": "press"}})");
    auto gui = mount(R"({"kind": "button", "id": "play", "text": "Play"})");

    click(*gui, "play");
    settle();
    ASSERT_EQ(playing("press"), 0U);

    // The file now holds a long sound, which still plays once the short one would have ended, as soon as it arrived.
    getFixture().package().setFile("content/ui/short.wav", makeTone(kRate * 2));
    getEngine().getAssets().reload("ui/short.wav");
    const std::vector<std::string> changed{"content/ui/short.wav"};
    getEngine().getEvents().emit(core::Engine::PackageChanged{.paths = changed});
    // clang-format off
    EXPECT_TRUE(getFixture().frameUntil([&] {
        click(*gui, "play");
        settle();
        return playing("press") == 1U;
    }));
    // clang-format on
}

} // namespace haylen::ui
