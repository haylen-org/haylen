// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `356fb4b4e4452cb495192442d9ea98f56330648ed61c64b66e17e44b4fb9e3e1`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"

namespace haylen::gpu {

// The base of an implementation of `haylen.gpu.DeviceRequester`, whose object fills the table of the contract with the functions of the class.
class DeviceRequesterProvider {
  public:
    virtual ~DeviceRequesterProvider() = default;

    DeviceRequesterProvider(const DeviceRequesterProvider&) = delete;
    DeviceRequesterProvider& operator=(const DeviceRequesterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] DeviceRequesterClient getClient() noexcept {
        return DeviceRequesterClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static DeviceRequesterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<DeviceRequesterProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual DeviceRequesterClient::Request request(Api api, HaylenSink items) = 0;
    virtual void answer(Api api, DeviceRequesterClient::Outcome outcome, std::string_view reason) = 0;
    [[nodiscard]] virtual DeviceRequesterClient::Made createVulkanInstance(const DeviceRequesterClient::VulkanInstanceOptions& options) = 0;
    [[nodiscard]] virtual std::uint64_t getVulkanPhysicalDevice(std::uint64_t instance) = 0;
    [[nodiscard]] virtual DeviceRequesterClient::Made createVulkanDevice(const DeviceRequesterClient::VulkanDeviceOptions& options) = 0;
    virtual void release() noexcept = 0;

  protected:
    DeviceRequesterProvider() = default;

  private:
    static HaylenResult requestEntry(void* self, uint32_t api, HaylenSink items, HaylenGpuDeviceRequesterRequest* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequesterClient::kName, "request", {}}, [&] { *result = DeviceRequesterClient::Request::toC(static_cast<DeviceRequesterProvider*>(self)->request(static_cast<Api>(api), items)); });
    }

    static HaylenResult answerEntry(void* self, uint32_t api, uint32_t outcome, HaylenString reason, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequesterClient::kName, "answer", {}}, [&] { static_cast<DeviceRequesterProvider*>(self)->answer(static_cast<Api>(api), static_cast<DeviceRequesterClient::Outcome>(outcome), haylen::core::ContractValues::fromC(reason)); });
    }

    static HaylenResult createVulkanInstanceEntry(void* self, const HaylenGpuDeviceRequesterVulkanInstanceOptions* options, HaylenGpuDeviceRequesterMade* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequesterClient::kName, "createVulkanInstance", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_DEVICE_REQUESTER_VULKAN_INSTANCE_OPTIONS_TYPE, "haylen.gpu.DeviceRequester.VulkanInstanceOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DeviceRequesterProvider*>(self)->getKnownChains(), DeviceRequesterClient::kName, "createVulkanInstance");
            *result = DeviceRequesterClient::Made::toC(static_cast<DeviceRequesterProvider*>(self)->createVulkanInstance(DeviceRequesterClient::VulkanInstanceOptions::fromC(*options)));
        });
        // clang-format on
    }

    static HaylenResult getVulkanPhysicalDeviceEntry(void* self, uint64_t instance, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequesterClient::kName, "getVulkanPhysicalDevice", {}}, [&] { *result = static_cast<DeviceRequesterProvider*>(self)->getVulkanPhysicalDevice(instance); });
    }

    static HaylenResult createVulkanDeviceEntry(void* self, const HaylenGpuDeviceRequesterVulkanDeviceOptions* options, HaylenGpuDeviceRequesterMade* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, DeviceRequesterClient::kName, "createVulkanDevice", {{options == nullptr ? nullptr : &options->header, HAYLEN_GPU_DEVICE_REQUESTER_VULKAN_DEVICE_OPTIONS_TYPE, "haylen.gpu.DeviceRequester.VulkanDeviceOptions"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<DeviceRequesterProvider*>(self)->getKnownChains(), DeviceRequesterClient::kName, "createVulkanDevice");
            *result = DeviceRequesterClient::Made::toC(static_cast<DeviceRequesterProvider*>(self)->createVulkanDevice(DeviceRequesterClient::VulkanDeviceOptions::fromC(*options)));
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, DeviceRequesterClient::kName, "release", {}}, [&]() noexcept { static_cast<DeviceRequesterProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenGpuDeviceRequesterTable& getTable() noexcept {
        static constexpr HaylenGpuDeviceRequesterTable table{.request = &DeviceRequesterProvider::requestEntry, .answer = &DeviceRequesterProvider::answerEntry, .createVulkanInstance = &DeviceRequesterProvider::createVulkanInstanceEntry, .getVulkanPhysicalDevice = &DeviceRequesterProvider::getVulkanPhysicalDeviceEntry, .createVulkanDevice = &DeviceRequesterProvider::createVulkanDeviceEntry, .release = &DeviceRequesterProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::gpu
