#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "JinglePlugin.h"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/SoundClient.hpp"
#include "haylen/audio/SoundObject.hpp"
#include "haylen/audio/SoundsClient.hpp"
#include "haylen/audio/Tap.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "io/LentPackageReader.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

// Plugins of every language take the sound files of the app, decoded or streamed, through `haylen.audio.Sounds` as the objects that the mixer plays.
class SoundsServiceTest : public ::testing::Test {
  protected:
    static constexpr std::uint32_t kRate = 48000;

    [[nodiscard]] static std::vector<std::uint8_t> makeTone() {
        return test::TestFiles::wav(kRate, 1, std::vector<float>(kRate, 0.25F));
    }
    [[nodiscard]] static std::string makeToneFile() {
        const std::vector<std::uint8_t> tone = makeTone();
        return {tone.begin(), tone.end()};
    }

    [[nodiscard]] Mixer& getMixer() {
        return app.engine().getService<Audio>().getMixer();
    }

    [[nodiscard]] HaylenResult play(const char* path, bool streamed, HaylenHandle& voice) {
        return static_cast<const TestJinglesTable*>(jingles.table)->play(jingles.self, path, streamed, &voice, &failure);
    }

    // Plays frames until the mix sounds, since the workers decode a streamed sound ahead of its voice.
    [[nodiscard]] bool hearTheMix() {
        const std::shared_ptr<Tap> tap = getMixer().tapMaster(getMixer().getSampleRate());
        std::vector<float> heard(static_cast<std::size_t>(getMixer().getSampleRate()) * tap->getChannels());
        // clang-format off
        const bool sounded = app.frameUntil([&] {
            std::ranges::fill(heard, 0.0F);
            static_cast<void>(tap->read(heard));
            return std::ranges::any_of(heard, [](float sample) { return std::abs(sample) > 0.0F; });
        });
        // clang-format on
        tap->close();
        return sounded;
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    test::EngineFixture app{{{"content/sfx/chime.wav", makeToneFile()}}, nullptr, {.appPlugins = {{.id = "c-jingles", .entry = &haylen_plugin_c_jingles}}}};
    SoundsClient sounds = app.engine().getClient<SoundsClient>();
    HaylenObject jingles = app.engine().findObject(core::Names::intern(TEST_JINGLES_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(SoundsServiceTest, APluginPlaysASoundFileOfTheAppDecodedAndStreamed) {
    for (const bool streamed : {false, true}) {
        HaylenHandle voice = 0;
        ASSERT_EQ(play("sfx/chime.wav", streamed, voice), HAYLEN_RESULT_OK) << message;
        EXPECT_TRUE(getMixer().isActive(voice));
        EXPECT_TRUE(hearTheMix()) << "streamed: " << streamed;
        getMixer().stop(voice);
        app.frames(5, 1.0 / 60.0);
    }

    HaylenHandle voice = 0;
    EXPECT_EQ(play("sfx/missing.wav", false, voice), HAYLEN_RESULT_FAILED);
    EXPECT_NE(message.find("sfx/missing.wav"), std::string::npos) << message;
}

// A file that a plugin holds in memory becomes a sound of the engine, which an asset type of a plugin hands out as its value.
TEST_F(SoundsServiceTest, AFileInMemoryBecomesASoundOfTheEngine) {
    const auto bytes = std::make_shared<const std::vector<std::uint8_t>>(makeTone());
    const SoundClient made = sounds.open(io::LentPackageReader::lend(std::make_shared<io::MemoryReader>(bytes)), {.name = "tone", .streamed = false});
    EXPECT_EQ(made.getInfo().frames, kRate);

    const HaylenInstance instance = sounds.getInstance(made);
    const SoundClient taken = sounds.fromInstance(instance);
    EXPECT_EQ(SoundObject::find(taken), SoundObject::find(made));
    taken.release();
    made.release();

    try {
        static_cast<void>(sounds.fromInstance({.type = instance.type + 1, .pointer = this}));
        FAIL() << "An object of another type became a sound.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::audio
