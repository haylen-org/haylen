#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/GpuApi.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "platform/ContractWindow.hpp"
#include "platform/GraphicsStartup.hpp"
#include "support/PlainWindow.hpp"

namespace haylen::platform {

class GraphicsStartupTest : public ::testing::Test {
  protected:
    // What the window and the devices of the test record, and how they answer, as the test says.
    struct Script {
        std::set<gpu::Device::Api> preparing;
        std::set<gpu::Device::Api> refusedWindows;
        std::set<gpu::Device::Api> refusedDevices;
        bool area = true;
        bool contextLost = false;
        bool detached = false;
        std::vector<std::string> calls;
    };

    // A window that records what the startup asks of it and opens for each graphics API as the script says.
    class RecordingWindow final : public test::PlainWindow {
      public:
        explicit RecordingWindow(Script& shared) noexcept : script(shared) {}

        void openFor(GpuApi value) override {
            const gpu::Device::Api asked = ContractWindow::read(value);
            script.calls.push_back("open " + name(asked));
            if (script.refusedWindows.contains(asked)) {
                throw std::runtime_error("The window refused this API.");
            }

            PlainWindow::openFor(value);
        }

        [[nodiscard]] bool hasArea() noexcept override {
            return script.area;
        }

        [[nodiscard]] GpuSurface getSurface() override {
            GpuSurface surface = PlainWindow::getSurface();
            surface.detached = script.detached;
            return surface;
        }

        [[nodiscard]] bool isContextLost() noexcept override {
            return script.contextLost;
        }

        void renewContext() override {
            script.calls.emplace_back("renew");
        }

        void closeSurface() noexcept override {
            script.calls.emplace_back("close");
            PlainWindow::closeSurface();
        }

      private:
        Script& script;
    };

    // The devices of a graphics API, which prepare and start as the script says.
    class RecordingDevices final : public gpu::Devices::Provider {
      public:
        RecordingDevices(gpu::Device::Api reported, Script& shared) noexcept : api(reported), script(shared) {}

        [[nodiscard]] bool prepare(const gpu::DeviceOptions&) override {
            script.calls.push_back("prepare " + name(api));
            return !script.preparing.contains(api);
        }

        [[nodiscard]] std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions&) override {
            script.calls.push_back((surface.has_value() ? "create " : "create offscreen ") + name(api));
            if (script.refusedDevices.contains(api)) {
                throw std::runtime_error("The device refused to start.");
            }

            return std::make_unique<gpu::NullDevice>(gpu::Device::Language::None, gpu::NullDevice::getDefaultCapabilities(), api);
        }

      private:
        gpu::Device::Api api;
        Script& script;
    };

    GraphicsStartupTest() : listener(core::Log::addListener([this](core::Log::Level level, std::string_view line) { record(level, line); })) {
        for (const gpu::Device::Api api : kApis) {
            gpu::Devices::add(api, std::make_unique<RecordingDevices>(api, script), devices.getLifetime());
        }
    }

    ~GraphicsStartupTest() override {
        core::Log::removeListener(listener);
    }

    GraphicsStartupTest(const GraphicsStartupTest&) = delete;
    GraphicsStartupTest& operator=(const GraphicsStartupTest&) = delete;

    void record(core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    }

    [[nodiscard]] std::unique_ptr<gpu::Device> open() {
        return startup.open(client, {});
    }

    [[nodiscard]] static std::string name(gpu::Device::Api api) {
        return std::string(core::EnumNames<gpu::Device::Api>::name(api));
    }

    static constexpr std::array<gpu::Device::Api, 3> kApis{gpu::Device::Api::Vulkan, gpu::Device::Api::OpenGl, gpu::Device::Api::WebGpu};

    Script script;
    core::LifetimeSource devices;
    GraphicsStartup startup{{kApis.begin(), kApis.end()}};
    RecordingWindow window{script};
    WindowClient client = window.getClient();
    std::vector<std::string> warnings;
    std::uint64_t listener = 0;
};

// An API whose window or device does not start closes the window and gives way to the next API in the order, and the log says why each one failed.
TEST_F(GraphicsStartupTest, FallsBackToTheNextApiWhenAWindowOrADeviceDoesNotStart) {
    script.refusedWindows.insert(gpu::Device::Api::Vulkan);
    script.refusedDevices.insert(gpu::Device::Api::OpenGl);
    const std::unique_ptr<gpu::Device> device = open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Device::Api::WebGpu);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "open vulkan", "close", "prepare openGl", "open openGl", "create openGl", "close", "prepare webGpu", "open webGpu", "create webGpu"}));
    ASSERT_EQ(warnings.size(), 2U);
    EXPECT_NE(warnings[0].find("The graphics API \"vulkan\" could not start. The window refused this API."), std::string::npos);
    EXPECT_NE(warnings[1].find("The graphics API \"openGl\" could not start. The device refused to start."), std::string::npos);
}

// An API that still prepares, or a window without area, holds the start, and the next call goes on from the same API with the window it opened.
TEST_F(GraphicsStartupTest, WaitsForAnApiThatPreparesAndForAWindowWithAnArea) {
    script.preparing.insert(gpu::Device::Api::Vulkan);
    EXPECT_EQ(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan"}));

    script.preparing.clear();
    script.area = false;
    EXPECT_EQ(open(), nullptr);
    EXPECT_EQ(ContractWindow::read(client.getApi()), gpu::Device::Api::Vulkan);

    script.area = true;
    script.calls.clear();
    const std::unique_ptr<gpu::Device> device = open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Device::Api::Vulkan);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "create vulkan"}));
    EXPECT_TRUE(warnings.empty());
}

TEST_F(GraphicsStartupTest, FailsWithItsSentenceOnceNoApiStarts) {
    script.refusedDevices = {gpu::Device::Api::Vulkan, gpu::Device::Api::OpenGl, gpu::Device::Api::WebGpu};
    try {
        const std::unique_ptr<gpu::Device> device = open();
        ADD_FAILURE() << "A device started although every API refused.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), GraphicsStartup::kFailure);
    }

    EXPECT_EQ(warnings.size(), 3U);
    EXPECT_EQ(ContractWindow::read(client.getApi()), gpu::Device::Api::None);
}

// The device of the next app starts from the API that started, without trying again the APIs that failed before it.
TEST_F(GraphicsStartupTest, StartsTheNextDeviceFromTheApiThatStarted) {
    script.refusedDevices.insert(gpu::Device::Api::Vulkan);
    ASSERT_NE(open(), nullptr);

    script.calls.clear();
    const std::unique_ptr<gpu::Device> next = open();
    ASSERT_NE(next, nullptr);
    EXPECT_EQ(next->getApi(), gpu::Device::Api::OpenGl);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare openGl", "create openGl"}));
}

// The first loss renews the device of the same API once, on a new context, and a loss of that replacement ends the app with the reason, which names the graphics API.
TEST_F(GraphicsStartupTest, ReplacesALostDeviceOnceOnANewContextAndEndsTheAppWhenTheReplacementIsLost) {
    ASSERT_NE(open(), nullptr);
    EXPECT_EQ(startup.recordLoss(), std::nullopt);

    script.calls.clear();
    ASSERT_NE(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "renew", "create vulkan"}));

    script.calls.clear();
    ASSERT_NE(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "create vulkan"}));
    EXPECT_EQ(startup.recordLoss(), std::optional<std::string>("The GPU device of \"vulkan\" stopped working again after it replaced a lost one, so the app cannot draw."));
}

// A replacement whose API no longer starts gives way to the next API in the order.
TEST_F(GraphicsStartupTest, FallsBackToTheNextApiWhenTheReplacementDoesNotStart) {
    ASSERT_NE(open(), nullptr);
    ASSERT_EQ(startup.recordLoss(), std::nullopt);

    script.refusedDevices.insert(gpu::Device::Api::Vulkan);
    script.calls.clear();
    const std::unique_ptr<gpu::Device> replacement = open();
    ASSERT_NE(replacement, nullptr);
    EXPECT_EQ(replacement->getApi(), gpu::Device::Api::OpenGl);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "renew", "create vulkan", "close", "prepare openGl", "open openGl", "create openGl"}));
}

// The replacement of a lost device waits while the window waits for its context, as a page waits for the browser to restore the WebGL2 context of its canvas.
TEST_F(GraphicsStartupTest, WaitsForTheContextOfTheWindowBeforeItReplacesALostDevice) {
    ASSERT_NE(open(), nullptr);
    ASSERT_EQ(startup.recordLoss(), std::nullopt);

    script.contextLost = true;
    script.calls.clear();
    EXPECT_EQ(open(), nullptr);
    EXPECT_TRUE(script.calls.empty());

    script.contextLost = false;
    ASSERT_NE(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "renew", "create vulkan"}));
}

// A window without its drawable, as an activity without its window, starts a device that draws into it directly offscreen, and a device of its context on the context alone.
TEST_F(GraphicsStartupTest, StartsTheDeviceOfAWindowWithoutItsDrawable) {
    script.detached = true;
    script.refusedDevices.insert(gpu::Device::Api::Vulkan);

    const std::unique_ptr<gpu::Device> device = open();

    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Device::Api::OpenGl);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "open vulkan", "create offscreen vulkan", "close", "prepare openGl", "open openGl", "create openGl"}));
}

} // namespace haylen::platform
