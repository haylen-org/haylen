// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `247b461ac3c16cf395c0f205bdf7cc4959740c30ab66688ef7c2b1cbb5f1fb1b`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/gpu/Api.hpp"

namespace haylen::gpu {

// The client of the interface `haylen.gpu.DeviceRequester`, which calls the table of its provider. Asks the GPU device for what its plugin needs before the device starts, such as the extensions of Vulkan that an upscaler records with, the adapter that an XR runtime composes on or a library that hooks the graphics API, and hears how the device started. The platform asks it before it creates the device of each graphics API that it tries, on the frame thread, and a plugin may load what it needs then, since its request runs right before the device. The engine lets the requester go once with `release`, and no call reaches it after that.
class DeviceRequesterClient final {
  public:
    // What an item of a request names.
    enum class ItemKind : std::uint32_t {
        Library,
        VulkanInstanceExtension,
        VulkanDeviceExtension,
        VulkanLayer,
        VulkanFeatures,
        WebGpuFeature,
    };

    // How the device of a graphics API started with a request.
    enum class Outcome : std::uint32_t {
        Met,
        Declined,
        Failed,
    };

    // What the requester asks of the device of a graphics API.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_REQUESTER_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceRequester.Request";

        bool asks{};
        bool required{};
        std::uint32_t oldestMajor{};
        std::uint32_t oldestMinor{};
        std::uint64_t adapter{};
        bool makesVulkanObjects{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceRequesterRequest toC(const Request& value) noexcept {
            HaylenGpuDeviceRequesterRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.asks = value.asks;
            result.required = value.required;
            result.oldestMajor = value.oldestMajor;
            result.oldestMinor = value.oldestMinor;
            result.adapter = value.adapter;
            result.makesVulkanObjects = value.makesVulkanObjects;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenGpuDeviceRequesterRequest& value) noexcept {
            Request result;
            result.asks = value.asks;
            result.required = value.required;
            result.oldestMajor = value.oldestMajor;
            result.oldestMinor = value.oldestMinor;
            result.adapter = value.adapter;
            result.makesVulkanObjects = value.makesVulkanObjects;
            result.next = value.header.next;
            return result;
        }
    };

    // An item of a request.
    struct Item {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_REQUESTER_ITEM_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceRequester.Item";

        DeviceRequesterClient::ItemKind kind{};
        std::string_view name{};
        std::uint32_t value{};
        std::span<const std::byte> data{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceRequesterItem toC(const Item& value) noexcept {
            HaylenGpuDeviceRequesterItem result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.value = value.value;
            result.data = haylen::core::ContractValues::toC(value.data);
            return result;
        }
        [[nodiscard]] static Item fromC(const HaylenGpuDeviceRequesterItem& value) noexcept {
            Item result;
            result.kind = static_cast<DeviceRequesterClient::ItemKind>(value.kind);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.value = value.value;
            result.data = haylen::core::ContractValues::fromC(value.data);
            result.next = value.header.next;
            return result;
        }
    };

    // An object of Vulkan that the requester made.
    struct Made {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_REQUESTER_MADE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceRequester.Made";

        std::int32_t vkResult{};
        std::uint64_t handle{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceRequesterMade toC(const Made& value) noexcept {
            HaylenGpuDeviceRequesterMade result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.vkResult = value.vkResult;
            result.handle = value.handle;
            return result;
        }
        [[nodiscard]] static Made fromC(const HaylenGpuDeviceRequesterMade& value) noexcept {
            Made result;
            result.vkResult = value.vkResult;
            result.handle = value.handle;
            result.next = value.header.next;
            return result;
        }
    };

    // What the requester makes the Vulkan instance with.
    struct VulkanInstanceOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_REQUESTER_VULKAN_INSTANCE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceRequester.VulkanInstanceOptions";

        std::uint64_t info{};
        std::uint64_t getInstanceProcAddress{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceRequesterVulkanInstanceOptions toC(const VulkanInstanceOptions& value) noexcept {
            HaylenGpuDeviceRequesterVulkanInstanceOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.info = value.info;
            result.getInstanceProcAddress = value.getInstanceProcAddress;
            return result;
        }
        [[nodiscard]] static VulkanInstanceOptions fromC(const HaylenGpuDeviceRequesterVulkanInstanceOptions& value) noexcept {
            VulkanInstanceOptions result;
            result.info = value.info;
            result.getInstanceProcAddress = value.getInstanceProcAddress;
            result.next = value.header.next;
            return result;
        }
    };

    // What the requester makes the Vulkan device with.
    struct VulkanDeviceOptions {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICE_REQUESTER_VULKAN_DEVICE_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.DeviceRequester.VulkanDeviceOptions";

        std::uint64_t physicalDevice{};
        std::uint64_t info{};
        std::uint64_t getInstanceProcAddress{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDeviceRequesterVulkanDeviceOptions toC(const VulkanDeviceOptions& value) noexcept {
            HaylenGpuDeviceRequesterVulkanDeviceOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.physicalDevice = value.physicalDevice;
            result.info = value.info;
            result.getInstanceProcAddress = value.getInstanceProcAddress;
            return result;
        }
        [[nodiscard]] static VulkanDeviceOptions fromC(const HaylenGpuDeviceRequesterVulkanDeviceOptions& value) noexcept {
            VulkanDeviceOptions result;
            result.physicalDevice = value.physicalDevice;
            result.info = value.info;
            result.getInstanceProcAddress = value.getInstanceProcAddress;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.DeviceRequester";

    DeviceRequesterClient() = default;
    explicit DeviceRequesterClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuDeviceRequesterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->request == nullptr) {
            return "the function \"request\"";
        }
        if (table->answer == nullptr) {
            return "the function \"answer\"";
        }
        if (table->createVulkanInstance == nullptr) {
            return "the function \"createVulkanInstance\"";
        }
        if (table->getVulkanPhysicalDevice == nullptr) {
            return "the function \"getVulkanPhysicalDevice\"";
        }
        if (table->createVulkanDevice == nullptr) {
            return "the function \"createVulkanDevice\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] DeviceRequesterClient::Request request(Api api, HaylenSink items) const {
        HaylenGpuDeviceRequesterRequest result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->request(self, static_cast<std::uint32_t>(api), items, &result, failure.getError());
        failure.check(code, kName, "request");
        return DeviceRequesterClient::Request::fromC(result);
    }

    void answer(Api api, DeviceRequesterClient::Outcome outcome, std::string_view reason) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->answer(self, static_cast<std::uint32_t>(api), static_cast<std::uint32_t>(outcome), haylen::core::ContractValues::toC(reason), failure.getError());
        failure.check(code, kName, "answer");
    }

    [[nodiscard]] DeviceRequesterClient::Made createVulkanInstance(const DeviceRequesterClient::VulkanInstanceOptions& options) const {
        const HaylenGpuDeviceRequesterVulkanInstanceOptions optionsValue = DeviceRequesterClient::VulkanInstanceOptions::toC(options);
        HaylenGpuDeviceRequesterMade result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createVulkanInstance(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createVulkanInstance");
        return DeviceRequesterClient::Made::fromC(result);
    }

    [[nodiscard]] std::uint64_t getVulkanPhysicalDevice(std::uint64_t instance) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getVulkanPhysicalDevice(self, instance, &result, failure.getError());
        failure.check(code, kName, "getVulkanPhysicalDevice");
        return result;
    }

    [[nodiscard]] DeviceRequesterClient::Made createVulkanDevice(const DeviceRequesterClient::VulkanDeviceOptions& options) const {
        const HaylenGpuDeviceRequesterVulkanDeviceOptions optionsValue = DeviceRequesterClient::VulkanDeviceOptions::toC(options);
        HaylenGpuDeviceRequesterMade result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createVulkanDevice(self, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createVulkanDevice");
        return DeviceRequesterClient::Made::fromC(result);
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenGpuDeviceRequesterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::DeviceRequesterClient::ItemKind> : EnumTable<haylen::gpu::DeviceRequesterClient::ItemKind> {
    static constexpr std::array<Entry, 6> kNames{{{"library", Value::Library}, {"vulkanInstanceExtension", Value::VulkanInstanceExtension}, {"vulkanDeviceExtension", Value::VulkanDeviceExtension}, {"vulkanLayer", Value::VulkanLayer}, {"vulkanFeatures", Value::VulkanFeatures}, {"webGpuFeature", Value::WebGpuFeature}}};
};

template <> struct EnumNames<haylen::gpu::DeviceRequesterClient::Outcome> : EnumTable<haylen::gpu::DeviceRequesterClient::Outcome> {
    static constexpr std::array<Entry, 3> kNames{{{"met", Value::Met}, {"declined", Value::Declined}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
