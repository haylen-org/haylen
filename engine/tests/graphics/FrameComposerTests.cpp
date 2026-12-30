#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/FrameTarget.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderGraph.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Composes frames from the entries of several sources: their order across sources and destinations, the passes of their own before the captures that take them, the screen image of entries that read the screen, the debug groups around passes, frames that fail and the counters of the composer and its sources.
class FrameComposerTest : public ::testing::Test {
  protected:
    // A source that records what the composer asks of it and the passes of its entries as they run, by its name and the entry, draws nothing and counts its composites as draw calls.
    class RecordingSource final : public FrameSource {
      public:
        // What the offscreen passes of an entry do with debug groups: nothing, a group around a pass with an empty group before it and a group inside it, the same failing inside the pass, a pop inside the pass of the group around it, or a group that the source leaves open.
        enum class Grouping {
            None,
            Balanced,
            FailsInPass,
            PopsInPass,
            LeavesOpen,
        };

        RecordingSource(std::string sourceName, std::vector<std::string>& sharedCalls) : label(std::move(sourceName)), calls(sharedCalls) {}

        void beginFrame(FrameComposer&) override {
            calls.push_back(label + " begin");
        }
        void closeEntry() override {}
        void prepare(FrameComposer&) override {
            calls.push_back(label + " prepare");
        }
        void upload(FrameComposer&) override {
            calls.push_back(label + " upload");
        }
        [[nodiscard]] bool readsScreen() const override {
            return reading;
        }
        [[nodiscard]] bool usesWindowDepth() const override {
            return deep;
        }
        void addOffscreenPasses(FrameComposer& frameComposer, std::size_t entry) override {
            frameComposer.getRenderGraph().addStep("recorded-step", [this, &frameComposer, entry](const RenderGraph&) { renderOffscreen(frameComposer, entry); });
        }
        void addCompositePasses(FrameComposer&, std::size_t entry, FrameTarget& target) override {
            target.addPass("recorded-composite", [this, entry, &target](const RenderGraph&) { composite(entry, target.getPass()); });
        }
        void endFrame() noexcept override {
            calls.push_back(label + " end");
        }
        void reportStats(debug::Counters& counters) const override {
            counters.add("drawCalls", "Draw calls", composites);
            counters.add("entries", "Entries", composites);
        }

        bool reading = false;
        bool deep = false;
        bool failing = false;
        Grouping grouping = Grouping::None;
        RenderTarget image;
        std::size_t composites = 0;
        bool drewColorOnly = false;

      private:
        void renderOffscreen(FrameComposer& frameComposer, std::size_t entry) {
            calls.push_back(label + " offscreen " + std::to_string(entry));
            if (grouping != Grouping::None) {
                renderGroups(frameComposer);
            }
        }

        void composite(std::size_t entry, const FramePass& pass) {
            if (failing) {
                throw std::runtime_error("The source failed.");
            }

            calls.push_back(label + " composite " + std::to_string(entry) + (pass.kind == FramePass::Kind::Image ? " image" : " swapchain"));
            drewColorOnly = pass.colorOnly;
            ++composites;
        }

        void renderGroups(FrameComposer& frameComposer) const {
            frameComposer.pushDebugGroup("outer");
            frameComposer.pushDebugGroup("empty");
            frameComposer.popDebugGroup();

            const gpu::Device::ColorAttachment attachment{.image = image.getColorAttachment(0)};
            frameComposer.beginPass({.colors = std::span(&attachment, 1), .label = "recorded-pass"});
            if (grouping == Grouping::PopsInPass) {
                frameComposer.popDebugGroup();
            }

            frameComposer.pushDebugGroup("inner");
            if (grouping == Grouping::FailsInPass) {
                throw std::runtime_error("The source failed inside its pass.");
            }

            frameComposer.popDebugGroup();
            frameComposer.endPass();
            if (grouping != Grouping::LeavesOpen) {
                frameComposer.popDebugGroup();
            }
        }

        std::string label;
        std::vector<std::string>& calls;
    };

    [[nodiscard]] gpu::NullDevice& getGpu() {
        return fixture.device().getGpu();
    }

    test::EngineFixture fixture;
    std::vector<std::string> log;
    FrameComposer composer{fixture.engine().getGraphics(), fixture.engine().getJobs()};
    RecordingSource first{"first", log};
    RecordingSource second{"second", log};
};

TEST_F(FrameComposerTest, DrawsEveryDestinationByOrderAndRendersCapturesAfterTheirEntries) {
    composer.addSource(first);
    composer.addSource(second);
    const RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    EXPECT_EQ(composer.addEntry(first, 0, 1), 0U);
    EXPECT_EQ(composer.addEntry(second, 0, 0), 0U);
    EXPECT_EQ(composer.addEntry(first, 1, 0), 0U);
    composer.beginCapture(target);
    EXPECT_TRUE(composer.isCapturing());
    EXPECT_EQ(composer.addEntry(first, 2, 0), 1U);
    EXPECT_EQ(composer.addEntry(second, 1, std::nullopt), 0U);
    composer.endCapture();
    EXPECT_EQ(composer.addEntry(second, 2, std::nullopt), 0U);
    log.clear();
    composer.endFrame(false);

    // The capture renders once the entries before its end rendered their own passes, then the screen draws its entries by their order and then in the order they began.
    const std::vector<std::string> expected{
        "first prepare", "second prepare", "first upload", "second upload", "first offscreen 0", "second offscreen 0", "first offscreen 1", "first offscreen 2", "second offscreen 1", "first composite 2 image", "second offscreen 2", "second composite 0 swapchain", "first composite 1 swapchain", "first composite 0 swapchain", "first end", "second end",
    };
    EXPECT_EQ(log, expected);
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 2U);
    EXPECT_FALSE(getGpu().getLastFrame().passes[0].swapchain);
    EXPECT_TRUE(getGpu().getLastFrame().passes[1].swapchain);
    EXPECT_EQ(composer.getStats().passes, 2U);
}

TEST_F(FrameComposerTest, DrawsTheScreenIntoAnImageWhileAnEntryReadsWhatLiesUnderIt) {
    composer.addSource(first);
    first.reading = true;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(first, 0, 0));
    log.clear();
    composer.endFrame(false);

    EXPECT_EQ(log[3], "first composite 0 image");
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 2U);
    EXPECT_EQ(getGpu().getLastFrame().passes[1].draws, 1);
    EXPECT_EQ(composer.getStats().drawCalls, 1U);
}

// The window has a depth and a stencil only while a source that uses them draws straight into it, and the pass tells every source which of the two it draws in.
TEST_F(FrameComposerTest, GivesTheWindowADepthOnlyForTheSourcesThatUseIt) {
    struct Case {
        bool deep = false;
        bool reading = false;
        bool colorOnly = false;
    };

    const std::array<Case, 3> cases{{{.colorOnly = true}, {.deep = true}, {.deep = true, .reading = true, .colorOnly = true}}};
    composer.addSource(first);
    composer.addSource(second);
    for (const Case& given : cases) {
        second.deep = given.deep;
        first.reading = given.reading;
        composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
        static_cast<void>(composer.addEntry(first, 0, 0));
        composer.endFrame(false);

        const gpu::NullDevice::PassRecord& window = getGpu().getLastFrame().passes.back();
        ASSERT_TRUE(window.swapchain);
        EXPECT_EQ(window.colorOnly, given.colorOnly);
        EXPECT_EQ(first.drewColorOnly, given.colorOnly && !given.reading);
    }
}

// A swapchain of standard range that shows Display P3 takes encoded colors of that space, so the screen draws its colors of sRGB into an image, and the copy into the swapchain converts them.
TEST_F(FrameComposerTest, DrawsTheScreenOfASwapchainOfDisplayP3IntoAnImage) {
    getGpu().setDisplayP3(true);
    FrameComposer wide{fixture.engine().getGraphics(), fixture.engine().getJobs()};
    wide.addSource(first);
    wide.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(wide.addEntry(first, 0, 0));
    log.clear();
    wide.endFrame(false);

    EXPECT_EQ(log[3], "first composite 0 image");
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 2U);
    EXPECT_FALSE(getGpu().getLastFrame().passes[0].swapchain);
    EXPECT_TRUE(getGpu().getLastFrame().passes[1].swapchain);
    EXPECT_EQ(getGpu().getLastFrame().passes[1].draws, 1);
}

TEST_F(FrameComposerTest, EndsAFailedFrameAndLetsEverySourceDropIt) {
    composer.addSource(first);
    composer.addSource(second);
    second.failing = true;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(second, 0, 0));
    log.clear();

    EXPECT_THROW(composer.endFrame(false), std::runtime_error);
    EXPECT_FALSE(composer.isPassOpen());
    EXPECT_EQ(log.back(), "second end");

    // The next frame starts clean on a device that the failed frame left between passes.
    second.failing = false;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    composer.endFrame(false);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 1U);
}

// A capture of the screen that the app asked for before a frame that failed takes the picture of the next frame, since the failed one drew nothing that it could read.
TEST_F(FrameComposerTest, AnswersTheReadsOfAFailedFrameWithTheNextOne) {
    composer.addSource(first);
    first.failing = true;
    int answers = 0;
    composer.readScreen([&answers](core::Result<Image>) { ++answers; });
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(first, 0, 0));
    EXPECT_THROW(composer.endFrame(false), std::runtime_error);
    composer.processReads();
    EXPECT_EQ(fixture.engine().getGraphics().getPendingReadCount(), 0U);

    first.failing = false;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(first, 0, 0));
    composer.endFrame(false);
    EXPECT_EQ(log[log.size() - 2], "first composite 0 image");
    composer.processReads();
    EXPECT_FALSE(composer.isReadingScreen());
    ASSERT_TRUE(fixture.frameUntil([&answers] { return answers > 0; }));
    EXPECT_EQ(answers, 1);
}

// A group pushed between passes reaches the device with the next pass, so a group around no pass never shows, and the screen stands in a group of its own.
TEST_F(FrameComposerTest, NamesThePassesByTheDebugGroupsAroundThemAndHidesGroupsWithoutPasses) {
    const RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    first.image = target;
    first.grouping = RecordingSource::Grouping::Balanced;
    composer.addSource(first);
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(first, 0, 0));
    composer.endFrame(false);

    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 2U);
    EXPECT_EQ(frame.passes[0].groups, "outer");
    EXPECT_EQ(frame.passes[1].groups, "haylen-screen");
}

TEST_F(FrameComposerTest, ClosesTheDebugGroupsOfAFrameThatFailsInsideAPass) {
    const RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    first.image = target;
    first.grouping = RecordingSource::Grouping::FailsInPass;
    composer.addSource(first);
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(first, 0, 0));
    EXPECT_THROW(composer.endFrame(false), std::runtime_error);
    EXPECT_FALSE(composer.isPassOpen());

    first.grouping = RecordingSource::Grouping::None;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    composer.endFrame(false);
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].groups, "haylen-screen");
}

// A pop without a group, a pop inside a pass of a group pushed between passes and a group left open fail, and the frame after them starts without their groups.
TEST_F(FrameComposerTest, RefusesDebugGroupsThatCloseWhereTheyDidNotOpen) {
    const RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    first.image = target;
    composer.addSource(first);
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    EXPECT_THROW(composer.popDebugGroup(), std::logic_error);
    composer.endFrame(false);

    for (const RecordingSource::Grouping grouping : {RecordingSource::Grouping::PopsInPass, RecordingSource::Grouping::LeavesOpen}) {
        first.grouping = grouping;
        composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
        static_cast<void>(composer.addEntry(first, 0, 0));
        EXPECT_THROW(composer.endFrame(false), std::logic_error);
        EXPECT_FALSE(composer.isPassOpen());
    }

    first.grouping = RecordingSource::Grouping::None;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    composer.endFrame(false);
    ASSERT_EQ(getGpu().getLastFrame().passes.size(), 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes[0].groups, "haylen-screen");
}

TEST_F(FrameComposerTest, ReportsItsCountersAndAddsTheCountersOfEverySourceByName) {
    composer.addSource(first);
    composer.addSource(second);
    first.reading = true;
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    static_cast<void>(composer.addEntry(first, 0, 0));
    static_cast<void>(composer.addEntry(second, 0, 1));
    composer.endFrame(false);

    debug::Counters counters;
    composer.reportStats(counters);
    std::vector<std::string_view> names;
    for (const debug::Counters::Counter& counter : counters.getCounters()) {
        names.push_back(counter.name);
    }

    EXPECT_EQ(names, (std::vector<std::string_view>{"passes", "drawCalls", "uploadedBytes", "pipelinesCompiled", "pipelinesRestored", "entries"}));
    EXPECT_EQ(counters.get("passes"), composer.getStats().passes);
    EXPECT_EQ(counters.get("drawCalls"), composer.getStats().drawCalls + 2U);
    EXPECT_EQ(counters.get("entries"), 2U);
}

TEST_F(FrameComposerTest, RefusesCapturesAndPresentationsWithoutTheirTargets) {
    composer.beginFrame(fixture.engine().getService<graphics::Viewport>(), math::Color::black());
    EXPECT_THROW(composer.beginCapture({}), std::invalid_argument);
    EXPECT_THROW(composer.endCapture(), std::logic_error);
    EXPECT_THROW(composer.present({}, 1, {16.0F, 16.0F}, math::Color::black(), false), std::invalid_argument);
    composer.endFrame(false);
}

} // namespace haylen::graphics
