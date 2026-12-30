#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Builds the render graph of frames of a composer: the order of its passes, the passes it drops, the graphs it refuses, the images of the device that its images share, the passes that run in one pass of the device and frames that repeat without allocating.
class RenderGraphTest : public ::testing::Test {
  protected:
    static constexpr RenderGraph::ImageDesc kColor{.width = 16, .height = 16, .format = gpu::Device::PixelFormat::Rgba8};
    static constexpr RenderGraph::ImageDesc kDepth{.width = 16, .height = 16, .format = gpu::Device::PixelFormat::Depth32Float};

    void beginFrame() {
        composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    }

    [[nodiscard]] gpu::NullDevice& getGpu() {
        return fixture.device().getGpu();
    }

    [[nodiscard]] RenderGraph& getGraph() noexcept {
        return composer.getRenderGraph();
    }

    [[nodiscard]] RenderGraph::Resource importTarget() {
        return getGraph().importImage("target", target.getColorAttachment(0), {.width = 16, .height = 16, .format = target.getTexture().getFormat()});
    }

    // Adds a pass that writes its name into the list of the passes that ran.
    [[nodiscard]] RenderGraph::Pass addLoggedPass(std::string_view name) {
        return getGraph().addPass(name, [this, name](const RenderGraph&) { ran.push_back(name); });
    }

    [[nodiscard]] std::string getCompileError() {
        try {
            getGraph().compile();
        } catch (const std::logic_error& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture fixture;
    FrameComposer composer{fixture.engine().getGraphics(), fixture.engine().getJobs()};
    RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    std::vector<std::string_view> ran;
};

// A pass that reads what a later pass of the list draws runs after it, and a pass whose image nothing reads never runs.
TEST_F(RenderGraphTest, OrdersThePassesByWhatTheyReadAndDropsThePassesThatNothingReads) {
    beginFrame();
    RenderGraph& graph = getGraph();
    const RenderGraph::Resource output = importTarget();
    const RenderGraph::Resource scene = graph.createImage("scene", kColor);
    const RenderGraph::Resource unused = graph.createImage("unused", kColor);

    const RenderGraph::Pass present = addLoggedPass("present");
    const RenderGraph::Pass draw = addLoggedPass("draw");
    const RenderGraph::Pass idle = addLoggedPass("idle");
    const RenderGraph::Resource drawn = graph.writeColor(draw, scene);
    graph.read(present, drawn);
    static_cast<void>(graph.writeColor(present, output));
    static_cast<void>(graph.writeColor(idle, unused));
    composer.endFrame(false);

    EXPECT_EQ(ran, (std::vector<std::string_view>{"draw", "present"}));
    const RenderGraph::Description description = graph.getDescription();
    ASSERT_GE(description.passes.size(), 3U);
    EXPECT_EQ(description.passes[0].devicePass, 1U);
    EXPECT_EQ(description.passes[1].devicePass, 0U);
    EXPECT_FALSE(description.passes[2].devicePass.has_value());

    // The two passes run before the pass of the screen.
    EXPECT_EQ(description.devicePasses, 3U);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);
}

TEST_F(RenderGraphTest, RefusesACycleWithThePassesOnItsPath) {
    beginFrame();
    RenderGraph& graph = getGraph();
    const RenderGraph::Resource first = graph.createImage("first", kColor);
    const RenderGraph::Resource second = graph.createImage("second", kColor);
    const RenderGraph::Pass a = addLoggedPass("a");
    const RenderGraph::Pass b = addLoggedPass("b");
    graph.read(a, graph.writeColor(b, first));
    graph.read(b, graph.writeColor(a, second));

    EXPECT_NE(getCompileError().find(R"("b" before "a" before "b")"), std::string::npos);
}

// An image that no pass drew holds nothing to sample or to keep, and a pass never samples an image it draws into.
TEST_F(RenderGraphTest, RefusesAReadBeforeAnyPassDrawsTheImageAndASampleOfWhatThePassDraws) {
    beginFrame();
    RenderGraph& graph = getGraph();
    const RenderGraph::Resource empty = graph.createImage("empty", kColor);
    const RenderGraph::Pass reading = addLoggedPass("reading");
    graph.read(reading, empty);
    static_cast<void>(graph.writeColor(reading, importTarget()));
    EXPECT_NE(getCompileError().find(R"(The pass "reading" of the render graph reads the image "empty" before any pass draws into it.)"), std::string::npos);

    beginFrame();
    const RenderGraph::Resource kept = graph.createImage("kept", kColor);
    const RenderGraph::Pass keeping = addLoggedPass("keeping");
    static_cast<void>(graph.writeColor(keeping, kept, {.load = gpu::Device::Load::Keep}));
    EXPECT_NE(getCompileError().find(R"(reads the image "kept" before any pass draws into it)"), std::string::npos);

    beginFrame();
    const RenderGraph::Resource output = importTarget();
    const RenderGraph::Pass looping = addLoggedPass("looping");
    graph.read(looping, output);
    static_cast<void>(graph.writeColor(looping, output));
    EXPECT_NE(getCompileError().find(R"(The pass "looping" of the render graph samples the image "target" that it draws into.)"), std::string::npos);

    // A version takes one writer, and a pass draws into images of one size.
    beginFrame();
    const RenderGraph::Resource once = graph.createImage("once", kColor);
    const RenderGraph::Resource small = graph.createImage("small", {.width = 8, .height = 8});
    const RenderGraph::Pass drawing = addLoggedPass("drawing");
    static_cast<void>(graph.writeColor(drawing, once));
    EXPECT_THROW(static_cast<void>(graph.writeColor(addLoggedPass("again"), once)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graph.writeColor(drawing, small)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graph.writeDepth(drawing, graph.createImage("color", kColor))), std::invalid_argument);
}

// Images whose lives do not overlap share one image of the device, so the frame takes less memory, and images that live at once never share one.
TEST_F(RenderGraphTest, SharesAnImageOfTheDeviceBetweenImagesWhoseLivesDoNotOverlap) {
    beginFrame();
    RenderGraph& graph = getGraph();
    const RenderGraph::Resource first = graph.createImage("first", kColor);
    const RenderGraph::Resource second = graph.createImage("second", kColor);
    const RenderGraph::Resource third = graph.createImage("third", kColor);
    const RenderGraph::Pass a = addLoggedPass("a");
    const RenderGraph::Pass b = addLoggedPass("b");
    const RenderGraph::Pass c = addLoggedPass("c");
    const RenderGraph::Pass d = addLoggedPass("d");
    graph.read(b, graph.writeColor(a, first));
    graph.read(c, graph.writeColor(b, second));
    graph.read(d, graph.writeColor(c, third));
    static_cast<void>(graph.writeColor(d, importTarget()));
    composer.endFrame(false);

    const RenderGraph::Description description = graph.getDescription();
    ASSERT_GE(description.images.size(), 4U);
    EXPECT_EQ(description.images[0].deviceImage, description.images[2].deviceImage);
    EXPECT_NE(description.images[0].deviceImage, description.images[1].deviceImage);
    EXPECT_EQ(description.deviceImages, 2U);
    EXPECT_EQ(description.deviceImageBytes * 3, description.imageBytes * 2);
    EXPECT_EQ(ran, (std::vector<std::string_view>{"a", "b", "c", "d"}));
}

// A pass that keeps what the pass before it drew into the same images runs in the same pass of the device, and a depth that lives inside that pass and that nothing samples takes an image that keeps nothing past it.
TEST_F(RenderGraphTest, RunsPassesThatKeepTheSameImagesInOnePassOfTheDevice) {
    beginFrame();
    RenderGraph& graph = getGraph();
    const RenderGraph::Resource scene = graph.createImage("scene", kColor);
    const RenderGraph::Resource depth = graph.createImage("depth", kDepth);
    const RenderGraph::Pass opaque = addLoggedPass("opaque");
    const RenderGraph::Pass blended = addLoggedPass("blended");
    const RenderGraph::Pass present = addLoggedPass("present");
    const RenderGraph::Resource drawn = graph.writeColor(blended, graph.writeColor(opaque, scene), {.load = gpu::Device::Load::Keep});
    static_cast<void>(graph.writeDepth(blended, graph.writeDepth(opaque, depth), {.load = gpu::Device::Load::Keep}));
    graph.read(present, drawn);
    static_cast<void>(graph.writeColor(present, importTarget()));
    composer.endFrame(false);

    const RenderGraph::Description description = graph.getDescription();
    EXPECT_EQ(description.devicePasses, 3U);
    EXPECT_EQ(description.passes[0].devicePass, description.passes[1].devicePass);
    EXPECT_TRUE(description.images[1].memoryless);
    EXPECT_FALSE(description.images[0].memoryless);
    EXPECT_EQ(ran, (std::vector<std::string_view>{"opaque", "blended", "present"}));
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 3U);
}

// A step runs between passes of the device in the place where it was added, so it ends the pass that the passes around it would share, and passes of two debug groups share none, so a capture of the GPU shows each group whole.
TEST_F(RenderGraphTest, RunsAStepBetweenThePassesAroundIt) {
    beginFrame();
    RenderGraph& graph = getGraph();
    RenderGraph::Resource output = importTarget();
    output = graph.writeColor(addLoggedPass("before"), output);
    // clang-format off
    graph.read(graph.addStep("step", [this](const RenderGraph&) {
        ran.push_back("step");
        EXPECT_FALSE(composer.isPassOpen());
    }), output);
    // clang-format on
    output = graph.writeColor(addLoggedPass("after"), output, {.load = gpu::Device::Load::Keep});
    graph.pushGroup("group");
    static_cast<void>(graph.writeColor(addLoggedPass("grouped"), output, {.load = gpu::Device::Load::Keep}));
    graph.popGroup();
    composer.endFrame(false);

    EXPECT_EQ(ran, (std::vector<std::string_view>{"before", "step", "after", "grouped"}));
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 4U);
    EXPECT_EQ(frame.passes[2].groups, "group");
}

// An image of a size that comes and goes, such as those of a blur whose radius moves, stays for the frame that needs it again, and goes back to the device once it waited long enough.
TEST_F(RenderGraphTest, KeepsTheImagesOfAFrameForLaterFramesAndDropsTheOnesThatWaited) {
    // clang-format off
    const auto draw = [this](bool blurs) {
        beginFrame();
        RenderGraph& graph = getGraph();
        const RenderGraph::Pass present = addLoggedPass("present");
        if (blurs) {
            graph.read(present, graph.writeColor(addLoggedPass("blur"), graph.createImage("blur", {.width = 8, .height = 8})));
        }

        static_cast<void>(graph.writeColor(present, importTarget()));
        composer.endFrame(false);
        fixture.engine().getGraphics().collectGarbage();
        return getGpu().getImageCount();
    };
    // clang-format on

    const std::size_t without = draw(false);
    EXPECT_EQ(draw(true), without + 1);
    EXPECT_EQ(draw(false), without + 1);
    EXPECT_EQ(draw(true), without + 1);
    for (std::uint32_t frame = 0; frame <= RenderGraph::kSpareFrames + 1; ++frame) {
        static_cast<void>(draw(false));
    }

    EXPECT_EQ(draw(false), without);
    EXPECT_EQ(draw(true), without + 1);
    EXPECT_EQ(draw(false), without + 1);

    // A device short of memory waits for none of them.
    composer.releaseSpareImages();
    fixture.engine().getGraphics().collectGarbage();
    EXPECT_EQ(getGpu().getImageCount(), without);
    EXPECT_EQ(draw(true), without + 1);
}

// Once the frames warmed up, building, compiling and running a graph that repeats the one before it allocates nothing.
TEST_F(RenderGraphTest, RunsAGraphThatRepeatsWithoutAllocating) {
    int runs = 0;
    for (int frame = 0; frame < 4; ++frame) {
        std::optional<test::AllocationTracker> tracker;
        if (frame == 3) {
            tracker.emplace();
        }

        beginFrame();
        RenderGraph& graph = getGraph();
        const RenderGraph::Resource scene = graph.createImage("scene", kColor);
        const RenderGraph::Pass draw = graph.addPass("draw", [&runs](const RenderGraph&) { ++runs; });
        const RenderGraph::Pass present = graph.addPass("present", [&runs](const RenderGraph&) { ++runs; });
        graph.read(present, graph.writeColor(draw, scene));
        static_cast<void>(graph.writeColor(present, importTarget()));
        composer.endFrame(false);
        if (tracker) {
            EXPECT_EQ(tracker->getAllocations(), 0U);
        }
    }

    EXPECT_EQ(runs, 8);
}

} // namespace haylen::graphics
