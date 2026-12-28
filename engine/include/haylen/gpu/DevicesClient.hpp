// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `bdd4ad531378bfe7217cf0555e052e3b143ea44831356e89f7bfe7243da535c7`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/DeviceFactoryClient.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"

namespace haylen::gpu {

// The client of the service `haylen.gpu.Devices`, which calls the table of its provider. The devices of every graphics API, which the platform tries in the order of the app when it opens its window. The devices of the build lie under every factory that plugins of the process add, and the factory added last answers for its API while its owner lasts. A device that is lost is replaced through the same factory, on which the app goes on with its objects.
class DevicesClient final {
  public:
    // A graphics API that has a device.
    struct ApiEntry {
        static constexpr std::uint64_t kType = HAYLEN_GPU_DEVICES_API_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.gpu.Devices.ApiEntry";

        Api api{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGpuDevicesApiEntry toC(const ApiEntry& value) noexcept {
            HaylenGpuDevicesApiEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.api = static_cast<std::uint32_t>(value.api);
            return result;
        }
        [[nodiscard]] static ApiEntry fromC(const HaylenGpuDevicesApiEntry& value) noexcept {
            ApiEntry result;
            result.api = static_cast<Api>(value.api);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.gpu.Devices";

    DevicesClient() = default;
    explicit DevicesClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuDevicesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(Api api, DeviceFactoryClient factory, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, static_cast<std::uint32_t>(api), factory.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle factory) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, factory, failure.getError());
        failure.check(code, kName, "remove");
    }

    void listApis(HaylenSink apis) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listApis(self, apis, failure.getError());
        failure.check(code, kName, "listApis");
    }

    [[nodiscard]] bool prepareUnder(HaylenHandle factory, const DeviceFactoryClient::Options& options) const {
        const HaylenGpuDeviceFactoryOptions optionsValue = DeviceFactoryClient::Options::toC(options);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepareUnder(self, factory, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "prepareUnder");
        return result;
    }

    [[nodiscard]] GraphicsDeviceClient createUnder(HaylenHandle factory, const GraphicsDeviceClient::Surface& surface, const DeviceFactoryClient::Options& options) const {
        const HaylenGpuGraphicsDeviceSurface surfaceValue = GraphicsDeviceClient::Surface::toC(surface);
        const HaylenGpuDeviceFactoryOptions optionsValue = DeviceFactoryClient::Options::toC(options);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createUnder(self, factory, &surfaceValue, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createUnder");
        failure.requireWhole<GraphicsDeviceClient>(result, kName, "createUnder");
        return GraphicsDeviceClient(result);
    }

  private:
    const HaylenGpuDevicesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
