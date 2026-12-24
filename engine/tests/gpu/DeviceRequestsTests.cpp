#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/gpu/DeviceRequest.hpp"
#include "haylen/gpu/DeviceRequesterProvider.hpp"
#include "haylen/gpu/DeviceRequests.hpp"
#include "haylen/gpu/DeviceRequestsClient.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::gpu {

class DeviceRequestsTest : public ::testing::Test {
  protected:
    // A requester of a plugin that asks the Vulkan device for an extension, a group of features, a library and a feature of WebGPU, and makes the objects of Vulkan itself.
    class PluginRequester final : public DeviceRequesterProvider {
      public:
        [[nodiscard]] DeviceRequesterClient::Request request(Api api, HaylenSink items) override {
            if (api != Api::Vulkan) {
                return {};
            }

            write(items, {.kind = DeviceRequesterClient::ItemKind::VulkanDeviceExtension, .name = "VK_KHR_example"});
            write(items, {.kind = DeviceRequesterClient::ItemKind::VulkanFeatures, .data = kFeatures});
            write(items, {.kind = DeviceRequesterClient::ItemKind::Library, .name = "hook"});
            write(items, {.kind = DeviceRequesterClient::ItemKind::WebGpuFeature, .value = 7});
            return {.asks = true, .required = false, .oldestMajor = 1, .oldestMinor = 2, .adapter = 42, .makesVulkanObjects = true};
        }

        void answer(Api api, DeviceRequesterClient::Outcome outcome, std::string_view reason) override {
            answers.push_back(std::string(core::EnumNames<Api>::name(api)) + " " + std::string(core::EnumNames<DeviceRequesterClient::Outcome>::name(outcome)) + " " + std::string(reason));
        }

        [[nodiscard]] DeviceRequesterClient::Made createVulkanInstance(const DeviceRequesterClient::VulkanInstanceOptions& options) override {
            instanceInfo = options.info;
            return {.vkResult = 0, .handle = 77};
        }

        [[nodiscard]] std::uint64_t getVulkanPhysicalDevice(std::uint64_t instance) override {
            return instance + 1;
        }

        [[nodiscard]] DeviceRequesterClient::Made createVulkanDevice(const DeviceRequesterClient::VulkanDeviceOptions& options) override {
            devicePhysical = options.physicalDevice;
            return {.vkResult = -3, .handle = 0};
        }

        void release() noexcept override {
            released = true;
        }

        static constexpr std::array<std::byte, 20> kFeatures{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4}};

        std::vector<std::string> answers;
        std::uint64_t instanceInfo = 0;
        std::uint64_t devicePhysical = 0;
        bool released = false;

      private:
        static void write(HaylenSink items, const DeviceRequesterClient::Item& item) {
            const HaylenGpuDeviceRequesterItem converted = DeviceRequesterClient::Item::toC(item);
            items.write(items.user, &converted);
        }
    };
};

// A plugin of any language adds a requester through `haylen.gpu.DeviceRequests`, whose request reaches the devices as a request of C++ with every item, and whose calls make the objects of Vulkan, and the requester leaves the requesters of the process once it is removed.
TEST_F(DeviceRequestsTest, TurnsTheRequestOfAPluginIntoARequestOfTheDevice) {
    test::EngineFixture fixture;
    const DeviceRequestsClient service(*fixture.engine().getKernel().getServices().find(DeviceRequestsClient::kName));
    PluginRequester plugin;
    const std::size_t before = DeviceRequests::getRequesters().size();
    const HaylenHandle handle = service.add(plugin.getClient(), "The test plugin", test::Owners::make(fixture.engine()));
    std::vector<std::shared_ptr<DeviceRequests::Requester>> requesters = DeviceRequests::getRequesters();
    ASSERT_EQ(requesters.size(), before + 1);
    DeviceRequests::Requester& added = *requesters.back();
    EXPECT_FALSE(added.request(Api::OpenGl).has_value());

    std::optional<DeviceRequest> request = added.request(Api::Vulkan);
    ASSERT_TRUE(request.has_value());
    EXPECT_EQ(request->owner, "The test plugin");
    EXPECT_FALSE(request->required);
    EXPECT_EQ(request->oldest, (DeviceRequest::Version{.major = 1, .minor = 2}));
    EXPECT_EQ(request->adapter, std::optional<std::uint64_t>(42));
    EXPECT_EQ(request->libraries, std::vector<std::string>{"hook"});
    EXPECT_EQ(request->webGpuFeatures, std::vector<std::uint32_t>{7});
    ASSERT_TRUE(request->vulkan.has_value());
    EXPECT_EQ(request->vulkan->deviceExtensions, std::vector<std::string>{"VK_KHR_example"});
    ASSERT_EQ(request->vulkan->features.size(), 1U);
    EXPECT_TRUE(std::ranges::equal(request->vulkan->features.front(), PluginRequester::kFeatures));

    // The calls of a request that makes the objects of Vulkan reach the plugin with the addresses of the structs of Vulkan and hand back what it made.
    const int info = 0;
    void* instance = nullptr;
    EXPECT_EQ(request->vulkan->createInstance(&info, nullptr, &instance), 0);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(instance), 77U);
    EXPECT_EQ(plugin.instanceInfo, reinterpret_cast<std::uintptr_t>(&info));
    void* physicalDevice = request->vulkan->getPhysicalDevice(instance);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(physicalDevice), 78U);
    void* device = nullptr;
    EXPECT_EQ(request->vulkan->createDevice(physicalDevice, &info, nullptr, &device), -3);
    EXPECT_EQ(device, nullptr);
    EXPECT_EQ(plugin.devicePhysical, 78U);

    added.answer(Api::Vulkan, DeviceRequests::Requester::Outcome::Declined, "The GPU lacks the extension.");
    EXPECT_EQ(plugin.answers, std::vector<std::string>{"vulkan declined The GPU lacks the extension."});

    // The engine lets the requester of the plugin go once it was removed and nothing holds its request anymore.
    service.remove(handle);
    EXPECT_EQ(DeviceRequests::getRequesters().size(), before);
    request.reset();
    requesters.clear();
    EXPECT_TRUE(plugin.released);
}

} // namespace haylen::gpu
