#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::platform {

// An app that nobody sees, as on a dedicated server, draws until its first complete frame, which tells that it loaded, and goes on without a picture from then on.
class UnseenAppTest : public ::testing::Test {
  protected:
    // Draws in its update, outside the stages that draw.
    class Painter final : public core::Plugin {
      public:
        explicit Painter(int& count) : updates(count) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.painter");
            definition.setName("Painter");
            definition.hook<&Painter::update>(core::Stages::kUpdate);
        }
        void update(core::Engine& engine, const StageContext&) {
            ++updates;
            graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawRect({0.0F, 0.0F, 10.0F, 10.0F}, {});
        }

      private:
        int& updates;
    };

    [[nodiscard]] std::uint64_t committed() {
        return app.device().getGpu().getCommittedFrames();
    }

    int updates = 0;

    // clang-format off
    test::EngineFixture app{{}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<Painter>(updates));
    }), {.unseen = true}};
    // clang-format on
};

TEST_F(UnseenAppTest, DrawsUntilItsFirstCompleteFrameAlsoAfterARestart) {
    ASSERT_TRUE(app.frameUntil([this] { return app.engine().isFrameComplete(); }));
    const std::uint64_t loaded = committed();
    EXPECT_GT(loaded, 0U);
    updates = 0;
    app.frames(20);
    EXPECT_EQ(updates, 20);
    EXPECT_EQ(committed(), loaded);
    EXPECT_FALSE(app.engine().isDrawing());
    EXPECT_TRUE(app.engine().isFrameComplete());

    // The app that starts again draws on a GPU device of its own, which has drawn nothing yet.
    app.restart();
    EXPECT_FALSE(app.engine().isFrameComplete());
    ASSERT_TRUE(app.frameUntil([this] { return app.engine().isFrameComplete(); }));
    EXPECT_GT(committed(), 0U);
}

// What an update draws leaves with its frame, so a server that plays for months keeps none of it.
TEST_F(UnseenAppTest, KeepsNothingOfWhatAnUpdateDraws) {
    ASSERT_TRUE(app.frameUntil([this] { return app.engine().isFrameComplete(); }));
    app.frames(3);

    graphics::FrameComposer& composer = app.engine().getFrameComposer();
    const graphics::RenderTarget target = app.engine().getGraphics().createRenderTarget(4, 4);
    for (int index = 0; index < 5; ++index) {
        composer.beginCapture(target);
        EXPECT_EQ(composer.getCurrentDestination(), 1U);
        composer.endCapture();
        app.frames(1);
    }
}

// A read of the screen answers at once instead of waiting for a frame that never draws, while a read of an image, which needs no picture of the app, arrives as anywhere else.
TEST_F(UnseenAppTest, AnswersAReadOfTheScreenAtOnceAndReadsImages) {
    std::string answer;
    // clang-format off
    app.engine().captureScreen([&answer](core::Result<graphics::Image> image) {
        answer = image.isOk() ? "image" : image.getFailure().code + ": " + image.getFailure().message;
    });
    // clang-format on
    EXPECT_EQ(answer, "unsupported: Nobody sees this app, as on a dedicated server, so it draws no picture to take. Take the picture in an app with a window.");

    ASSERT_TRUE(app.frameUntil([this] { return app.engine().isFrameComplete(); }));
    bool read = false;
    // clang-format off
    app.engine().getGraphics().readTarget(app.engine().getGraphics().createRenderTarget(4, 4), [&read](core::Result<graphics::Image> image) {
        read = image.isOk();
    });
    // clang-format on
    EXPECT_TRUE(app.frameUntil([&read] { return read; }));
    EXPECT_FALSE(app.engine().isDrawing());
}

} // namespace haylen::platform
