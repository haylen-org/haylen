#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/NativeInteropClient.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"
#include "haylen/graphics/FrameSourceProvider.hpp"
#include "haylen/graphics/FrameSourcesClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/Owners.hpp"

namespace haylen::graphics {

// Hands plugins the native objects and the native scopes of the GPU device through `haylen.gpu.NativeInterop`: a renderer of a plugin records into the pass that the composer opened and between the passes of the frame, and a call that breaks the rules of the device fails with a result of the contract.
class NativeInteropTest : public ::testing::Test {
  protected:
    // A renderer of a plugin that opens a native scope on an image of its own between passes for its offscreen entry and one inside the pass of the composer for its entry, and keeps the last failure.
    class NativeSource final : public FrameSourceProvider {
      public:
        static constexpr std::uint64_t kScreen = 1;
        static constexpr std::uint64_t kOffscreen = 2;

        void beginFrame(const FrameSourceClient::Frame&) override {}
        void closeEntry() override {}
        void prepare() override {}
        void upload() override {}
        [[nodiscard]] bool readsScreen() noexcept override {
            return false;
        }
        // The composer asks for the images of every entry before the passes of the frame, and only the offscreen entry fills one.
        void renderOffscreen(std::uint64_t entry) override {
            if (entry != kOffscreen) {
                return;
            }

            const std::array<HaylenGpuNativeInteropUse, 1> uses{gpu::NativeInteropClient::Use::toC({.image = image})};
            try {
                static_cast<void>(interop.beginScope(uses));
                interop.endScope(uses);
                ++offscreenScopes;
            } catch (const core::ContractError& error) {
                failure = error.getResult();
            }
        }
        void composite(std::uint64_t, const FrameSourceClient::Pass&) override {
            if (fails) {
                static_cast<void>(interop.beginScope({}));
                throw std::runtime_error("The commands of the plugin failed.");
            }

            try {
                static_cast<void>(interop.beginScope({}));
                interop.endScope({});
                ++passScopes;
            } catch (const core::ContractError& error) {
                failure = error.getResult();
            }
        }
        void endFrame() noexcept override {}
        [[nodiscard]] FrameSourceClient::Stats getStats() noexcept override {
            return {};
        }

        gpu::NativeInteropClient interop;
        std::uint64_t image = 0;
        int offscreenScopes = 0;
        int passScopes = 0;
        bool fails = false;
        HaylenResult failure = HAYLEN_RESULT_OK;
    };

    [[nodiscard]] static HaylenResult resultOf(const auto& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    test::EngineFixture fixture;
    gpu::NativeInteropClient interop = fixture.engine().getClient<gpu::NativeInteropClient>();
    gpu::NullDevice& gpu = fixture.device().getGpu();
};

TEST_F(NativeInteropTest, RecordsIntoThePassOfTheComposerAndBetweenThePassesOfAFrame) {
    NativeSource plugin;
    plugin.interop = interop;
    const gpu::Device::Image target = gpu.makeImage({.width = 2, .height = 2, .kind = gpu::Device::ImageKind::RenderTarget, .label = "plugin"});
    plugin.image = target.id;
    FrameSourcesClient sources = fixture.engine().getClient<FrameSourcesClient>();
    const HaylenHandle handle = sources.add(plugin.getClient(), test::Owners::make(fixture.engine()));

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&sources, handle](core::Engine&) {
        static_cast<void>(sources.addEntry(handle, NativeSource::kScreen, 0));
        sources.addOffscreenEntry(handle, NativeSource::kOffscreen);
    });
    // clang-format on

    EXPECT_EQ(plugin.failure, HAYLEN_RESULT_OK);
    EXPECT_EQ(plugin.offscreenScopes, 1);
    EXPECT_EQ(plugin.passScopes, 1);
    EXPECT_EQ(gpu.getLastFrame().nativeScopes, 2);
    EXPECT_EQ(interop.getImage(target.id).handle, target.id);
    sources.remove(handle);
    gpu.destroy(target);
}

// The failure ends its frame with the scope that it left open, so the error screen draws and the window lets go of its surface.
TEST_F(NativeInteropTest, EndsTheFrameOfAPluginThatFailsInsideItsScope) {
    NativeSource plugin;
    plugin.interop = interop;
    plugin.fails = true;
    FrameSourcesClient sources = fixture.engine().getClient<FrameSourcesClient>();
    const HaylenHandle handle = sources.add(plugin.getClient(), test::Owners::make(fixture.engine()));

    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&sources, handle](core::Engine&) { static_cast<void>(sources.addEntry(handle, NativeSource::kScreen, 0)); });
    // clang-format on
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("The commands of the plugin failed."), std::string::npos);
    EXPECT_NO_THROW(gpu.detachSurface());
    gpu.attachSurface({.size = {.width = 640, .height = 480, .windowWidth = 640, .windowHeight = 480}});

    fixture.frames(2);
    EXPECT_GT(fixture.engine().getFrameComposer().getStats().passes, 0U);
    sources.remove(handle);
}

// The image that is gone fails with `stale`, and the uses that name one image twice, a scope inside a scope and an end without its uses fail with `invalid`, so a plugin learns what it broke while the device keeps its frame.
TEST_F(NativeInteropTest, AnswersTheResultsOfTheContractForScopesThatBreakTheRules) {
    const gpu::Device::Image target = gpu.makeImage({.width = 2, .height = 2, .kind = gpu::Device::ImageKind::RenderTarget, .label = "plugin"});
    const std::array<HaylenGpuNativeInteropUse, 1> once{gpu::NativeInteropClient::Use::toC({.image = target.id})};
    const std::array<HaylenGpuNativeInteropUse, 2> twice{once[0], once[0]};
    EXPECT_EQ(resultOf([&]() { static_cast<void>(interop.getImage(target.id + 1000)); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&]() { static_cast<void>(interop.beginScope(twice)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&]() { interop.endScope({}); }), HAYLEN_RESULT_INVALID);

    static_cast<void>(interop.beginScope(once));
    EXPECT_EQ(resultOf([&]() { static_cast<void>(interop.beginScope({})); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&]() { interop.endScope({}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&]() { interop.endScope(once); }), HAYLEN_RESULT_OK);
    gpu.destroy(target);
}

} // namespace haylen::graphics
