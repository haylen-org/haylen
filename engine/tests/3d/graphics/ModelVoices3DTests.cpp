#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Decoders.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"
#include "support/LogListener.hpp"
#include "support/TestApplication.hpp"

namespace haylen::graphics3d {

class ModelVoices3DTest : public ::testing::Test {
  protected:
    // The audio of an app that reads the sound files of the engine, so it starts after the audio plugin and stops before every plugin of the engine.
    class ChosenAudio final : public core::Plugin, public audio::Audio {
      public:
        static constexpr std::string_view kId = "test.chosen-audio";

        void define(core::PluginDefinition& definition) override {
            definition.setId(kId);
            definition.setName("Chosen audio");
            definition.provide(static_cast<audio::Audio&>(*this));
            definition.require(audio::Decoders::kService, decodersObject);
        }

        void start(core::Engine& engine) override {
            openMixer({.device = false, .keepsTime = true}, engine.getJobs());
        }

        void stop(core::Engine& engine) override {
            endMixer(engine.getJobs());
        }

        void setBackground(core::Engine& engine, bool value) override {
            engine.setBackgroundAudio(value);
        }

      private:
        HaylenObject decodersObject{};
    };

    // clang-format off
    ModelVoices3DTest() : app(test::GltfFiles::getPackageFiles(), std::make_unique<test::TestApplication>(nullptr, [](core::PluginSet& set) {
        set.add(std::make_unique<ChosenAudio>());
        set.choose(audio::Audio::kService, ChosenAudio::kId);
    })) {}
    // clang-format on

    test::EngineFixture app;
};

// The audio that the app chose stops before the 3D graphics stop the voices of the models, which then have nothing left to stop.
TEST_F(ModelVoices3DTest, StopTheirVoicesAfterTheAudioOfTheAppStopped) {
    core::Engine& engine = app.engine();
    auto& graphics = engine.getService<Graphics3DPlugin>();
    const std::shared_ptr<nodes::World> world = engine.getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes3d::NodeTree3D> tree = world->getTree<nodes3d::NodeTree3D>();
    const std::shared_ptr<RenderWorld3D> renderWorld = graphics.getRenderWorld(*world);
    static_cast<void>(graphics.instantiate(engine.getAssets().load<Model3D>("model3d", "audio-graph.glb"), *tree, {}, {}));
    audio::Mixer& mixer = engine.getService<audio::Audio>().getMixer();
    ASSERT_TRUE(app.frameUntil([&mixer] { return mixer.isPlaying(); }));

    std::vector<std::string> problems;
    // clang-format off
    test::LogListener listener([&problems](core::Log::Level level, std::string_view line) {
        if (level >= core::Log::Level::Warning) {
            problems.emplace_back(line);
        }
    });
    // clang-format on
    engine.stop();
    EXPECT_FALSE(engine.getService<audio::Audio>().getMixer().isPlaying());
    EXPECT_TRUE(problems.empty()) << problems.front();
}

} // namespace haylen::graphics3d
