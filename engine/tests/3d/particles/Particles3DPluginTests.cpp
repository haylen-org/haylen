#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/particles/ParticleEffect3D.hpp"
#include "haylen/3d/particles/ParticleSystem3D.hpp"
#include "haylen/3d/particles/Particles3DPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::particles3d {

// Plays an app with a drop in its package that sounds as it lands.
class Particles3DPluginTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::map<std::string, std::string> makeFiles() {
        const std::vector<std::uint8_t> tone = test::TestFiles::wav(48000, 1, std::vector<float>(48000, 0.5F));
        return {
            {"content/effects/drop.particles3d", R"({"rate": 0, "observers": [{"condition": "age", "above": 0.1, "action": "sound", "sound": "tone.wav"}]})"},
            {"content/effects/tone.wav", std::string(tone.begin(), tone.end())},
        };
    }

    test::EngineFixture fixture{makeFiles()};
};

TEST_F(Particles3DPluginTest, PlaysTheSoundThatAnEffectOfAFileNames) {
    core::Engine& engine = fixture.engine();
    const auto effect = engine.getAssets().load<std::shared_ptr<ParticleEffect3D>>("particles3d", "effects/drop.particles3d");
    const std::shared_ptr<ParticleSystem3D> drops = engine.getService<Particles3DPlugin>().makeSystem(*effect);

    drops->getEmitter(0)->burst(1);
    drops->update(0.05F);
    EXPECT_EQ(engine.getService<audio::Audio>().getMixer().getVoiceCount(), 0U);

    drops->update(0.1F);
    EXPECT_EQ(engine.getService<audio::Audio>().getMixer().getVoiceCount(), 1U);
}

} // namespace haylen::particles3d
