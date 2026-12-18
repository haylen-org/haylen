#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "support/EngineFixture.hpp"
#include "support/RecordingScene.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// A plugin that orders its update before the scenes updates before them and updates late after them, in the same frame.
class FrameOrderTest : public ::testing::Test {
  protected:
    // Writes the updates that the scene ran when each hook of the plugin runs.
    class Watcher final : public Plugin {
      public:
        Watcher(const test::RecordingScene& watched, std::vector<std::string>& entries) : scene(watched), log(entries) {}

        void define(PluginDefinition& definition) override {
            definition.setId("test.watcher");
            definition.setName("Watcher");
            definition.hook<&Watcher::update>(Stages::kUpdate, {.before = {"haylen.scenes"}, .after = {}});
            definition.hook<&Watcher::lateUpdate>(Stages::kLateUpdate);
            definition.hook<&Watcher::render>(Stages::kRender);
        }
        void update(Engine&, const StageContext&) {
            log.push_back("update " + std::to_string(scene.updates));
        }
        void lateUpdate(Engine&, const StageContext&) {
            log.push_back("lateUpdate " + std::to_string(scene.updates));
        }
        void render(Engine&, const StageContext&) {
            log.push_back("render");
        }

      private:
        const test::RecordingScene& scene;
        std::vector<std::string>& log;
    };

    std::vector<std::string> sceneLog;
    std::vector<std::string> log;
    std::shared_ptr<test::RecordingScene> scene = std::make_shared<test::RecordingScene>("main", sceneLog);
    // clang-format off
    test::EngineFixture app{{}, std::make_unique<test::TestApplication>([this](Engine& engine) {
        engine.getService<SceneManager>().push(scene);
    }, [this](PluginSet& set) {
        set.add(std::make_unique<Watcher>(*scene, log));
    })};
    // clang-format on
};

TEST_F(FrameOrderTest, RunsTheLateUpdateOfPluginsAfterTheScenesUpdated) {
    app.frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{"update 0", "lateUpdate 1", "render", "update 1", "lateUpdate 2", "render"}));
}

} // namespace haylen::core
