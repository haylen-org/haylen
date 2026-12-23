#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/DeviceRequestList.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceOptions.hpp"
#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/gpu/DeviceRequests.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/WindowClient.hpp"
#include "platform/ContractWindow.hpp"
#include "runtime/GraphicsStartup.hpp"
#include "support/PlainWindow.hpp"

namespace haylen::platform {

class GraphicsStartupTest : public ::testing::Test {
  protected:
    // What the window and the devices of the test record, and how they answer, as the test says.
    struct Script {
        std::set<gpu::Api> preparing;
        std::set<gpu::Api> refusedWindows;
        std::set<gpu::Api> refusedDevices;
        bool area = true;
        bool contextLost = false;
        bool detached = false;
        std::map<gpu::Api, std::set<std::string>> extensions;
        std::vector<std::string> calls;
    };

    // A window that records what the startup asks of it and opens for each graphics API as the script says.
    class RecordingWindow final : public test::PlainWindow {
      public:
        explicit RecordingWindow(Script& shared) noexcept : script(shared) {}

        void openFor(gpu::Api value) override {
            const gpu::Api asked = value;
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
        RecordingDevices(gpu::Api reported, Script& shared) noexcept : api(reported), script(shared) {}

        [[nodiscard]] bool prepare(const gpu::DeviceOptions&) override {
            script.calls.push_back("prepare " + name(api));
            return !script.preparing.contains(api);
        }

        [[nodiscard]] std::unique_ptr<gpu::Device> create(const std::optional<gpu::Surface>& surface, const gpu::DeviceOptions& options) override {
            script.calls.push_back((surface.has_value() ? "create " : "create offscreen ") + name(api));
            if (script.refusedDevices.contains(api)) {
                throw std::runtime_error("The device refused to start.");
            }

            meet(options);

            return std::make_unique<gpu::NullDevice>(gpu::Language::None, gpu::NullDevice::getDefaultCapabilities(), api);
        }

      private:
        // Meets the device extensions of Vulkan that the script lets the API offer, as a device meets the parts of a request that its graphics API has.
        void meet(const gpu::DeviceOptions& options) {
            gpu::DeviceRequestList requests(options.requests);
            const std::set<std::string>& offered = script.extensions[api];
            for (std::size_t index = 0; index < requests.size(); ++index) {
                const gpu::DeviceRequest& request = requests.get(index);
                const bool met = !request.vulkan || std::ranges::all_of(request.vulkan->deviceExtensions, [&offered](const std::string& extension) { return offered.contains(extension); });
                if (!met) {
                    requests.refuse(index, request.owner + " needs an extension that this device does not offer.");
                }
            }
        }

        gpu::Api api;
        Script& script;
    };

    // A requester that asks every device for one device extension of Vulkan and writes down how each device started.
    class RecordingRequester final : public gpu::DeviceRequests::Requester {
      public:
        RecordingRequester(std::string called, bool isRequired, std::string asked, std::vector<std::string>& answers) : owner(std::move(called)), required(isRequired), extension(std::move(asked)), heard(answers) {}

        [[nodiscard]] std::optional<gpu::DeviceRequest> request(gpu::Api) override {
            gpu::DeviceRequest made{.owner = owner, .required = required};
            made.vulkan = gpu::DeviceRequest::Vulkan{.deviceExtensions = {extension}};
            return made;
        }

        void answer(gpu::Api answered, Outcome outcome, const std::string& reason) override {
            const std::string told = owner + " " + name(answered) + " " + std::string(core::EnumNames<Outcome>::name(outcome));
            heard.push_back(reason.empty() ? told : told + ": " + reason);
        }

      private:
        std::string owner;
        bool required;
        std::string extension;
        std::vector<std::string>& heard;
    };

    GraphicsStartupTest() : listener(core::Log::addListener([this](core::Log::Level level, std::string_view line) { record(level, line); })) {
        for (const gpu::Api api : kApis) {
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
        return startup.open(client, {}, {});
    }

    [[nodiscard]] static std::string name(gpu::Api api) {
        return std::string(core::EnumNames<gpu::Api>::name(api));
    }

    static constexpr std::array<gpu::Api, 3> kApis{gpu::Api::Vulkan, gpu::Api::OpenGl, gpu::Api::WebGpu};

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
    script.refusedWindows.insert(gpu::Api::Vulkan);
    script.refusedDevices.insert(gpu::Api::OpenGl);
    const std::unique_ptr<gpu::Device> device = open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Api::WebGpu);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "open vulkan", "close", "prepare openGl", "open openGl", "create openGl", "close", "prepare webGpu", "open webGpu", "create webGpu"}));
    ASSERT_EQ(warnings.size(), 2U);
    EXPECT_NE(warnings[0].find("The graphics API \"vulkan\" could not start. The window refused this API."), std::string::npos);
    EXPECT_NE(warnings[1].find("The graphics API \"openGl\" could not start. The device refused to start."), std::string::npos);
}

// An API that still prepares, or a window without area, holds the start, and the next call goes on from the same API with the window it opened.
TEST_F(GraphicsStartupTest, WaitsForAnApiThatPreparesAndForAWindowWithAnArea) {
    script.preparing.insert(gpu::Api::Vulkan);
    EXPECT_EQ(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan"}));

    script.preparing.clear();
    script.area = false;
    EXPECT_EQ(open(), nullptr);
    EXPECT_EQ(client.getApi(), gpu::Api::Vulkan);

    script.area = true;
    script.calls.clear();
    const std::unique_ptr<gpu::Device> device = open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Api::Vulkan);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "create vulkan"}));
    EXPECT_TRUE(warnings.empty());
}

TEST_F(GraphicsStartupTest, FailsWithItsSentenceOnceNoApiStarts) {
    script.refusedDevices = {gpu::Api::Vulkan, gpu::Api::OpenGl, gpu::Api::WebGpu};
    try {
        const std::unique_ptr<gpu::Device> device = open();
        ADD_FAILURE() << "A device started although every API refused.";
    } catch (const std::runtime_error& error) {
        EXPECT_STREQ(error.what(), GraphicsStartup::kFailure);
    }

    EXPECT_EQ(warnings.size(), 3U);
    EXPECT_EQ(client.getApi(), gpu::Api::None);
}

// The device of the next app starts from the API that started, without trying again the APIs that failed before it.
TEST_F(GraphicsStartupTest, StartsTheNextDeviceFromTheApiThatStarted) {
    script.refusedDevices.insert(gpu::Api::Vulkan);
    ASSERT_NE(open(), nullptr);

    script.calls.clear();
    const std::unique_ptr<gpu::Device> next = open();
    ASSERT_NE(next, nullptr);
    EXPECT_EQ(next->getApi(), gpu::Api::OpenGl);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare openGl", "create openGl"}));
}

// A loss renews the device of the same API on a new context, a loss long after the replacement presented is a loss of its own, and a loss soon after it ends the app with the reason, which names the graphics API.
TEST_F(GraphicsStartupTest, ReplacesALostDeviceOnANewContextAndEndsTheAppWhenTheReplacementIsLostSoon) {
    const std::chrono::steady_clock::time_point start{};
    ASSERT_NE(open(), nullptr);
    startup.recordFrame(start);
    EXPECT_EQ(startup.recordLoss(start), std::nullopt);

    script.calls.clear();
    ASSERT_NE(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "renew", "create vulkan"}));

    script.calls.clear();
    ASSERT_NE(open(), nullptr);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "create vulkan"}));

    const std::chrono::steady_clock::time_point presented = start + std::chrono::hours(1);
    startup.recordFrame(presented);
    const std::chrono::steady_clock::time_point later = presented + GraphicsStartup::kRepeatedLoss;
    EXPECT_EQ(startup.recordLoss(later), std::nullopt);
    ASSERT_NE(open(), nullptr);
    startup.recordFrame(later);
    EXPECT_EQ(startup.recordLoss(later + GraphicsStartup::kRepeatedLoss / 2), std::optional<std::string>("The GPU device of \"vulkan\" stopped working again after it replaced a lost one, so the app cannot draw."));
}

// A replacement whose API no longer starts gives way to the next API in the order.
TEST_F(GraphicsStartupTest, FallsBackToTheNextApiWhenTheReplacementDoesNotStart) {
    ASSERT_NE(open(), nullptr);
    ASSERT_EQ(startup.recordLoss({}), std::nullopt);

    script.refusedDevices.insert(gpu::Api::Vulkan);
    script.calls.clear();
    const std::unique_ptr<gpu::Device> replacement = open();
    ASSERT_NE(replacement, nullptr);
    EXPECT_EQ(replacement->getApi(), gpu::Api::OpenGl);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "renew", "create vulkan", "close", "prepare openGl", "open openGl", "create openGl"}));
}

// The replacement of a lost device waits while the window waits for its context, as a page waits for the browser to restore the WebGL2 context of its canvas.
TEST_F(GraphicsStartupTest, WaitsForTheContextOfTheWindowBeforeItReplacesALostDevice) {
    ASSERT_NE(open(), nullptr);
    ASSERT_EQ(startup.recordLoss({}), std::nullopt);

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
    script.refusedDevices.insert(gpu::Api::Vulkan);

    const std::unique_ptr<gpu::Device> device = open();

    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Api::OpenGl);
    EXPECT_EQ(script.calls, (std::vector<std::string>{"prepare vulkan", "open vulkan", "create offscreen vulkan", "close", "prepare openGl", "open openGl", "create openGl"}));
}

// The devices of each graphics API take the requests of the requesters of the process: a required request that an API cannot meet gives way to the next API, an optional one that the API that starts cannot meet is declined, and every requester hears how each device it asked something of started.
TEST_F(GraphicsStartupTest, GivesTheDevicesTheRequestsOfTheRequestersOfTheProcess) {
    script.extensions[gpu::Api::OpenGl] = {"needed"};
    core::LifetimeSource requesters;
    std::vector<std::string> heard;
    gpu::DeviceRequests::add(std::make_shared<RecordingRequester>("The needing plugin", true, "needed", heard), requesters.getLifetime());
    gpu::DeviceRequests::add(std::make_shared<RecordingRequester>("The wishing plugin", false, "impossible", heard), requesters.getLifetime());
    const std::unique_ptr<gpu::Device> device = open();
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->getApi(), gpu::Api::OpenGl);

    const std::string refused = "The needing plugin needs an extension that this device does not offer.";
    EXPECT_EQ(heard, (std::vector<std::string>{"The needing plugin vulkan failed: " + refused, "The wishing plugin vulkan failed: " + refused, "The needing plugin openGl met", "The wishing plugin openGl declined: The wishing plugin needs an extension that this device does not offer."}));
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_NE(warnings[0].find("The graphics API \"vulkan\" could not start. " + refused), std::string::npos);
}

} // namespace haylen::platform
