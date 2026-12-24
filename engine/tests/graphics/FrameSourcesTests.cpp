#include <gtest/gtest.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"
#include "haylen/graphics/FrameSourceProvider.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/Owners.hpp"

namespace haylen::graphics {

// Draws the frame sources of plugins that `haylen.graphics.FrameSources` adds: their entries among the canvases of 2D by their order, a source whose owner ends while the frame renders and the entries that a frame refuses once it renders.
class FrameSourcesTest : public ::testing::Test {
  protected:
    // An entry that the source drew, with the draws that the pass of the screen held before it.
    struct Composite {
        std::uint64_t entry = 0;
        std::uint64_t destination = 0;
        int drawsBefore = 0;
    };

    // A renderer of a plugin that draws nothing and records the frames it begins and the entries it draws, which may end its owner or add an entry from inside a draw.
    class PluginSource final : public FrameSourceProvider {
      public:
        explicit PluginSource(const gpu::NullDevice& device) : gpu(device) {}

        void beginFrame(const FrameSourceClient::Frame& frame) override {
            framebuffer = frame.framebuffer;
            ++begun;
        }
        void closeEntry() override {}
        void prepare() override {}
        void upload() override {}
        [[nodiscard]] bool readsScreen() noexcept override {
            return false;
        }
        void renderOffscreen(std::uint64_t) override {}
        void composite(std::uint64_t entry, const FrameSourceClient::Pass& pass) override {
            composites.push_back({.entry = entry, .destination = pass.destination, .drawsBefore = gpu.getCurrentFrame().passes.back().draws});
            if (ending != 0) {
                lifetimes.end(ending);
            }

            if (sources.isPresent()) {
                try {
                    static_cast<void>(sources.addEntry(handle, entry + 1, 0));
                } catch (const core::ContractError& failure) {
                    refusal = failure.getResult();
                }
            }
        }
        void endFrame() noexcept override {
            ++ended;
        }
        [[nodiscard]] FrameSourceClient::Stats getStats() noexcept override {
            return {.drawCalls = composites.size()};
        }

        std::vector<Composite> composites;
        math::Vec2 framebuffer;
        int begun = 0;
        int ended = 0;
        core::LifetimesClient lifetimes;
        HaylenOwner ending = 0;
        FrameSourcesClient sources;
        HaylenHandle handle = 0;
        HaylenResult refusal = HAYLEN_RESULT_OK;

      private:
        const gpu::NullDevice& gpu;
    };

    test::EngineFixture fixture;
    FrameSourcesClient sources = fixture.engine().getClient<FrameSourcesClient>();
    PluginSource plugin{fixture.device().getGpu()};
};

TEST_F(FrameSourcesTest, DrawsTheEntriesOfAPluginAmongTheCanvasesOf2DByTheirOrder) {
    const HaylenHandle handle = sources.add(plugin.getClient(), test::Owners::make(fixture.engine()));

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, handle](core::Engine& engine) {
        graphics2d::Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
        renderer.beginScreen({.order = 2});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
        EXPECT_EQ(sources.addEntry(handle, 7, 1), 0U);
        renderer.beginScreen({.order = 0});
        renderer.drawRect({0.0F, 0.0F, 8.0F, 8.0F}, math::Color::white());
    });
    // clang-format on

    // The canvas of order 0 draws before the entry of order 1, and the canvas of order 2 after it, though it began first.
    ASSERT_EQ(plugin.composites.size(), 1U);
    EXPECT_EQ(plugin.composites[0].entry, 7U);
    EXPECT_EQ(plugin.composites[0].destination, 0U);
    const int screenDraws = fixture.device().getGpu().getLastFrame().passes.back().draws;
    EXPECT_GT(plugin.composites[0].drawsBefore, 0);
    EXPECT_LT(plugin.composites[0].drawsBefore, screenDraws);
    EXPECT_EQ(plugin.framebuffer, fixture.engine().getService<Viewport>().getFramebufferSize());
    EXPECT_GE(plugin.ended, 1);
    sources.remove(handle);
}

// The source that leaves inside a draw is destroyed once no call of the frame can still be inside it, and draws none of its other entries.
TEST_F(FrameSourcesTest, DrawsNoMoreOfASourceWhoseOwnerEndsWhileTheFrameRenders) {
    plugin.lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    plugin.ending = plugin.lifetimes.create({});
    const HaylenHandle handle = sources.add(plugin.getClient(), plugin.ending);
    bool first = true;

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this, handle, &first](core::Engine&) {
        if (std::exchange(first, false)) {
            static_cast<void>(sources.addEntry(handle, 1, 0));
            static_cast<void>(sources.addEntry(handle, 2, 1));
        }
    });
    // clang-format on

    ASSERT_EQ(plugin.composites.size(), 1U);
    EXPECT_EQ(plugin.composites[0].entry, 1U);
    EXPECT_EQ(plugin.ended, 0);
    const int begun = plugin.begun;
    fixture.frames(2);
    EXPECT_EQ(plugin.begun, begun);
    EXPECT_THROW(sources.remove(handle), core::ContractError);
}

TEST_F(FrameSourcesTest, RefusesAnEntryOnceTheFrameRenders) {
    plugin.handle = sources.add(plugin.getClient(), test::Owners::make(fixture.engine()));
    plugin.sources = sources;

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [this](core::Engine&) {
        static_cast<void>(sources.addEntry(plugin.handle, 1, 0));
    });
    // clang-format on

    ASSERT_EQ(plugin.composites.size(), 1U);
    EXPECT_EQ(plugin.refusal, HAYLEN_RESULT_INVALID);
    sources.remove(plugin.handle);
}

} // namespace haylen::graphics
