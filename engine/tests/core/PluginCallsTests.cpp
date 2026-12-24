#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <future>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <varn/dataview/DataView.h>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/PluginCalls.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoderProvider.hpp"
#include "haylen/graphics/ImageDecodersClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

// Workers call the objects that plugins add to registries, and an object that leaves is free of calls once its owner ended, such as the decoder of images of this test, which holds its call until the test lets it go.
class PluginCallsTest : public ::testing::Test {
  protected:
    static constexpr std::chrono::seconds kBound{20};

    // A decoder of images of one pixel, whose decode waits inside the plugin.
    class HeldDecoder final : public graphics::ImageDecoderProvider {
      public:
        void listExtensions(HaylenSink extensions) noexcept override {
            const HaylenGraphicsImageDecoderExtension held = graphics::ImageDecoderClient::Extension::toC({.text = ".held"});
            extensions.write(extensions.user, &held);
        }
        [[nodiscard]] bool recognizes(std::span<const std::byte> file) override {
            return file.size() == 4 && file.front() == std::byte{'H'};
        }
        [[nodiscard]] graphics::ImageDecoderClient::Size measure(std::span<const std::byte>) override {
            return {.width = 1, .height = 1, .pixels = graphics::ImageDecoderClient::Pixels::Rgba8};
        }
        void decode(std::span<const std::byte>, varn_dataview* target) override {
            entered.set_value();
            static_cast<void>(released.get_future().wait_for(kBound));
            varn::dataview::DataView::share(target).data()[0] = std::byte{255};
            left = true;
        }

        std::promise<void> entered;
        std::promise<void> released;
        std::atomic<bool> left = false;
    };

    test::EngineFixture fixture{{{"content/art/sign.held", "HELD"}}};
};

// The end of the owner returns only once the decode that ran inside the plugin ended, the load that it served still arrives, and no later load reaches the plugin.
TEST_F(PluginCallsTest, TheEndOfAnOwnerWaitsForTheCallsInsideItsPlugin) {
    fixture.frames(1);
    HeldDecoder decoder;
    const auto lifetimes = fixture.engine().getClient<LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(fixture.engine().getClient<graphics::ImageDecodersClient>().add(decoder.getClient(), owner));

    assets::Manager& assets = fixture.engine().getAssets();
    const auto loading = assets.loadAsync<std::shared_ptr<graphics::Image>>("image", "art/sign.held");
    std::future<void> entered = decoder.entered.get_future();
    ASSERT_TRUE(fixture.frameUntil([&entered] { return entered.wait_for(std::chrono::seconds(0)) == std::future_status::ready; }));

    // Another thread lets the decode go on while the frame thread ends the owner.
    // clang-format off
    std::thread releasing([&decoder] {
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        decoder.released.set_value();
    });
    // clang-format on
    lifetimes.end(owner);
    EXPECT_TRUE(decoder.left);
    releasing.join();

    ASSERT_TRUE(fixture.frameUntil([&loading] { return loading.getState() != assets::LoadState::Loading; }));
    EXPECT_EQ(loading.getError(), nullptr);
    EXPECT_THROW(static_cast<void>(assets.decode<std::shared_ptr<graphics::Image>>("image", "art/other.held", {'H', 'E', 'L', 'D'})), assets::LoadError);
}

// The frame thread brings the bytes of a file of the network, so the close of the calls ends a wait for them instead of waiting for it, and the call fails with the sentence that its object left.
TEST_F(PluginCallsTest, TheCloseEndsAWaitThatOnlyTheFrameThreadServes) {
    PluginCalls calls("The decoder of the test");
    std::mutex mutex;
    std::condition_variable changed;
    std::promise<void> waiting;
    std::optional<HaylenResult> failure;
    bool over = false;

    // clang-format off
    std::thread reading([&] {
        try {
            calls.run([&] {
                const PluginCalls::Wait wait(mutex, changed);
                std::unique_lock lock(mutex);
                waiting.set_value();
                over = changed.wait_for(lock, kBound, [&wait] { return wait.isOver(); });
                throw ContractError(HAYLEN_RESULT_FAILED, "The file did not arrive.");
            });
        } catch (const ContractError& error) {
            failure = error.getResult();
        }
    });
    // clang-format on
    EXPECT_EQ(waiting.get_future().wait_for(kBound), std::future_status::ready);
    calls.close();
    reading.join();

    EXPECT_TRUE(over);
    EXPECT_EQ(failure, HAYLEN_RESULT_STALE);
    EXPECT_THROW(calls.run([] {}), ContractError);
    EXPECT_FALSE(calls.ask([] { return true; }));
}

} // namespace haylen::core
