#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "gpu/NullDevice.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/graphics/PresenterClient.hpp"
#include "haylen/graphics/PresenterProvider.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::graphics {

class PresenterServiceTest : public ::testing::Test {
  protected:
    // A plugin that wraps `haylen.graphics.Presenter` the way the frame generation of a GPU vendor does: it takes the image of the screen and a spare image, and presents the image of the screen as a frame of its own before every frame of the app that shows its window.
    class Inserter final : public core::Plugin, public PresenterProvider {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.inserter");
            definition.wrap(PresenterClient::kName, PresenterProvider::getObject(), wrapped);
        }

        [[nodiscard]] PresenterClient::Needs getNeeds() noexcept override {
            return {.screenImage = true, .spareImages = 1};
        }

        void mark(PresenterClient::FrameMarker marker, std::uint64_t frame) noexcept override {
            ++marks;
            PresenterClient(wrapped).mark(marker, frame);
        }

        void beforeInputSample(std::uint64_t frame) override {
            PresenterClient(wrapped).beforeInputSample(frame);
        }

        // A frame whose window shows nothing hands no image of the screen, so it presents nothing of its own.
        void present(const PresenterClient::Frame& frame) override {
            spares = frame.spares.size();
            const PresenterClient inner(wrapped);
            if (frame.screen != 0) {
                ++presented;
                inner.presentImage(frame.screen, 0);
            }

            inner.present(frame);
        }

        void presentImage(std::uint64_t image, std::int32_t surface) override {
            PresenterClient(wrapped).presentImage(image, surface);
        }

        std::uint64_t presented = 0;
        std::uint64_t marks = 0;
        std::size_t spares = 0;

      private:
        HaylenObject wrapped{};
    };
};

// A presenter of a plugin presents frames of its own between the frames of the app, which the swapchain presents as many times.
TEST_F(PresenterServiceTest, PresentsTheFramesThatAPresenterOfAPluginInserts) {
    Inserter* inserter = nullptr;
    // clang-format off
    test::EngineFixture fixture({}, std::make_unique<test::TestApplication>(nullptr, [&inserter](core::PluginSet& set) {
        auto plugin = std::make_unique<Inserter>();
        inserter = plugin.get();
        set.add(std::move(plugin));
    }));
    // clang-format on
    ASSERT_NE(inserter, nullptr);

    const std::uint64_t before = fixture.device().getGpu().getPresents();
    const std::uint64_t presentedBefore = inserter->presented;
    fixture.frames(3);
    const std::uint64_t frames = inserter->presented - presentedBefore;

    EXPECT_GT(frames, 0U);
    EXPECT_EQ(fixture.device().getGpu().getPresents() - before, 2 * frames);
    EXPECT_EQ(inserter->spares, 1U);
    EXPECT_GT(inserter->marks, 0U);
}

} // namespace haylen::graphics
