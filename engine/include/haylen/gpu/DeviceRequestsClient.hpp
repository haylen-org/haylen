// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `681bf9ed114ac207f0a15a07565b0dc864b9bf5bd703efb0ffaa57710c455f50`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/gpu/DeviceRequesterClient.hpp"

namespace haylen::gpu {

// The client of the service `haylen.gpu.DeviceRequests`, which calls the table of its provider. The requesters that plugins of the process add, which the platform asks in the order they were added before it creates the GPU device of each graphics API that it tries, the stage of the creation of the device: a requester asks for extensions, features, layers, the adapter, a library that loads first or makes the objects of Vulkan itself, and a required request that a graphics API cannot meet makes the platform try the next API of the order of the app.
class DeviceRequestsClient final {
  public:
    static constexpr std::string_view kName = "haylen.gpu.DeviceRequests";

    DeviceRequestsClient() = default;
    explicit DeviceRequestsClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuDeviceRequestsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(DeviceRequesterClient requester, std::string_view name, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, requester.getObject(), haylen::core::ContractValues::toC(name), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle requester) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, requester, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGpuDeviceRequestsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
