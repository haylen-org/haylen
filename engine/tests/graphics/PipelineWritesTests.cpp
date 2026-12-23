#include <array>

#include <gtest/gtest.h>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/platform/Event.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// The engine asks the GPU device to keep its pipelines for the next run once a burst of compilations is over, in the background and when it stops, and frames that compile nothing ask for nothing.
class PipelineWritesTest : public ::testing::Test {
  protected:
    static constexpr double kFrameSeconds = 1.0 / 60.0;

    PipelineWritesTest() {
        app.frames(getFrames(Device::kPipelineWriteDelay) + 10);
    }

    [[nodiscard]] static int getFrames(double seconds) {
        return static_cast<int>(seconds / kFrameSeconds);
    }

    [[nodiscard]] gpu::NullDevice& gpu() noexcept {
        return app.device().getGpu();
    }

    // Makes a pipeline, which the device counts as compiled.
    void compile() {
        const gpu::Device::Program program = gpu().makeProgram({.label = "empty"});
        const std::array<gpu::Device::ColorTarget, 1> colors{};
        static_cast<void>(gpu().makePipeline({.program = program, .colors = colors, .swapchain = true, .label = "empty"}));
    }

    test::EngineFixture app;
};

TEST_F(PipelineWritesTest, WritesOnceNoPipelineCompiledForAWhile) {
    const int writes = gpu().getPipelineWrites();
    compile();
    app.frames(getFrames(Device::kPipelineWriteDelay) / 2);
    compile();
    app.frames(getFrames(Device::kPipelineWriteDelay) - 10);
    EXPECT_EQ(gpu().getPipelineWrites(), writes);

    app.frames(20);
    EXPECT_EQ(gpu().getPipelineWrites(), writes + 1);
    app.frames(getFrames(Device::kPipelineWriteDelay) * 2);
    EXPECT_EQ(gpu().getPipelineWrites(), writes + 1);
}

// A world that streams its areas in compiles something every few seconds, so its pipelines reach the disk within a bound.
TEST_F(PipelineWritesTest, WritesWithinABoundWhilePipelinesKeepCompiling) {
    const int writes = gpu().getPipelineWrites();
    for (int second = 0; second < static_cast<int>(Device::kPipelineWriteLimit) - 1; ++second) {
        compile();
        app.frames(getFrames(1.0));
    }

    EXPECT_EQ(gpu().getPipelineWrites(), writes);
    compile();
    app.frames(getFrames(1.0) * 2);
    EXPECT_EQ(gpu().getPipelineWrites(), writes + 1);
}

TEST_F(PipelineWritesTest, WritesAtOnceInTheBackgroundAndWhenTheAppStops) {
    const int writes = gpu().getPipelineWrites();
    compile();
    app.engine().handleEvent({.type = platform::Event::Type::Suspended});
    EXPECT_EQ(gpu().getPipelineWrites(), writes + 1);

    app.engine().handleEvent({.type = platform::Event::Type::Resumed});
    compile();
    app.engine().stop();
    EXPECT_EQ(gpu().getPipelineWrites(), writes + 2);
}

} // namespace haylen::graphics
