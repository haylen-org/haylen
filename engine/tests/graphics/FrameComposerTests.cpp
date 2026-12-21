#include <gtest/gtest.h>

#include <cstddef>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/debug/Counters.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FramePass.hpp"
#include "haylen/graphics/FrameSource.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics {

// Composes frames from the entries of several sources: their order across sources and destinations, the passes of their own before the captures that take them, the screen image of entries that read the screen, frames that fail and the counters of the composer and its sources.
class FrameComposerTest : public ::testing::Test {
  protected:
    // A source that records what the composer asks of it, by its name and the entry, draws nothing and counts its composites as draw calls.
    class RecordingSource final : public FrameSource {
      public:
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
        void renderOffscreen(FrameComposer&, std::size_t entry) override {
            calls.push_back(label + " offscreen " + std::to_string(entry));
        }
        void composite(FrameComposer&, std::size_t entry, const FramePass& pass) override {
            if (failing) {
                throw std::runtime_error("The source failed.");
            }

            calls.push_back(label + " composite " + std::to_string(entry) + (pass.kind == FramePass::Kind::Image ? " image" : " swapchain"));
            ++composites;
        }
        void endFrame() noexcept override {
            calls.push_back(label + " end");
        }
        void reportStats(debug::Counters& counters) const override {
            counters.add("drawCalls", "Draw calls", composites);
            counters.add("entries", "Entries", composites);
        }

        bool reading = false;
        bool failing = false;
        std::size_t composites = 0;

      private:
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

    EXPECT_EQ(names, (std::vector<std::string_view>{"passes", "drawCalls", "uploadedBytes", "entries"}));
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
