#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TimerScheduler.hpp"
#include "haylen/platform/Window.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::platform {

// While the window system takes no frame of the window, such as a Wayland compositor whose outputs sleep, the frames run the app and draw nothing, and the app draws again as soon as the window system takes frames.
class TakingFramesTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::uint64_t committed() {
        return app.device().getGpu().getCommittedFrames();
    }

    // Writes the stages of each frame, and at its end whether it drew the app.
    class Witness final : public core::Plugin {
      public:
        explicit Witness(std::vector<std::string>& entries) : log(entries) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.witness");
            definition.setName("Witness");
            definition.hook<&Witness::update>(core::Stages::kUpdate);
            definition.hook<&Witness::render>(core::Stages::kRender);
            definition.hook<&Witness::ui>(core::Stages::kUi);
            definition.hook<&Witness::overlay>(core::Stages::kOverlay);
            definition.hook<&Witness::endFrame>(core::Stages::kEndFrame);
        }
        void update(core::Engine&, const StageContext&) {
            log.emplace_back("update");
        }
        void render(core::Engine&, const StageContext&) {
            log.emplace_back("render");
        }
        void ui(core::Engine&, const StageContext&) {
            log.emplace_back("ui");
        }
        void overlay(core::Engine&, const StageContext&) {
            log.emplace_back("overlay");
        }
        void endFrame(core::Engine&, const StageContext& stage) {
            log.emplace_back(stage.drawing ? "end of a drawn frame" : "end");
        }

      private:
        std::vector<std::string>& log;
    };

    std::vector<std::string> log;
    // clang-format off
    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<Witness>(log));
    })};
    // clang-format on
};

TEST_F(TakingFramesTest, RunsTimersWithoutDrawingWhileTheWindowTakesNoFrame) {
    app.frames(10);
    int ticks = 0;
    static_cast<void>(app.engine().getService<core::TimerScheduler>().every(0.1, [&ticks] { ++ticks; }));

    app.device().setTakingFrames(false);
    const std::uint64_t before = committed();
    app.frames(60);
    EXPECT_GE(ticks, 9);
    EXPECT_EQ(committed(), before);
    EXPECT_FALSE(app.engine().isDrawing());
}

// A plugin that finishes the work of a frame, such as the network, does so in every frame, while nothing that draws runs in one that nobody sees.
TEST_F(TakingFramesTest, EndsAFrameThatDrawsNothing) {
    app.engine().setRedraw(Window::Redraw::Always);
    app.frames(2);
    log.clear();
    app.frames(1);
    EXPECT_EQ(log, (std::vector<std::string>{"update", "render", "ui", "overlay", "end of a drawn frame"}));

    app.device().setTakingFrames(false);
    log.clear();
    app.frames(2);
    EXPECT_EQ(log, (std::vector<std::string>{"update", "end", "update", "end"}));
}

TEST_F(TakingFramesTest, DrawsAtOnceWhenTheWindowTakesFramesAgain) {
    app.frames(10);
    app.device().setTakingFrames(false);
    app.engine().requestRedraw();
    app.frames(30);
    const std::uint64_t before = committed();

    app.device().setTakingFrames(true);
    app.frames(1);
    EXPECT_EQ(committed(), before + 1);
    EXPECT_TRUE(app.engine().isDrawing());
}

} // namespace haylen::platform
