// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `c589d46bb4d9e393bf7d3a4ae26990621c8d620234fc5ce169619b2119620601`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGpu.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/gpu/Api.hpp"
#include "haylen/gpu/CaptureTool.hpp"
#include "haylen/gpu/DeviceCapabilities.hpp"
#include "haylen/gpu/GraphicsDeviceClient.hpp"
#include "haylen/gpu/GraphicsQueueClient.hpp"
#include "haylen/gpu/Language.hpp"

namespace haylen::gpu {

// The client of the service `haylen.gpu.Device`, which calls the table of its provider. The GPU device that draws every frame of the app, as the plugin `haylen.graphics` started it. A device that the engine replaces after a loss keeps its graphics API, so what this service answers stays the same while the app runs.
class DeviceClient final {
  public:
    static constexpr std::string_view kName = "haylen.gpu.Device";
    static constexpr std::string_view kAbsent = "This app has no GPU device.";

    DeviceClient() = default;
    explicit DeviceClient(HaylenObject object) noexcept : table(static_cast<const HaylenGpuDeviceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] Api getApi() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<Api>(table->getApi(self));
    }

    [[nodiscard]] Language getLanguage() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<Language>(table->getLanguage(self));
    }

    [[nodiscard]] DeviceCapabilities getCapabilities() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenGpuDeviceCapabilities result{};
        table->getCapabilities(self, &result);
        return DeviceCapabilities::fromC(result);
    }

    [[nodiscard]] CaptureTool getCaptureTool() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        uint32_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getCaptureTool(self, &result, failure.getError());
        failure.check(code, kName, "getCaptureTool");
        return static_cast<CaptureTool>(result);
    }

    [[nodiscard]] GraphicsDeviceClient getGraphicsDevice() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGraphicsDevice(self, &result, failure.getError());
        failure.check(code, kName, "getGraphicsDevice");
        failure.requireWholeBorrowed<GraphicsDeviceClient>(result, kName, "getGraphicsDevice");
        return GraphicsDeviceClient(result);
    }

    [[nodiscard]] GraphicsQueueClient getPreparationQueue() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPreparationQueue(self, &result, failure.getError());
        failure.check(code, kName, "getPreparationQueue");
        failure.requireWhole<GraphicsQueueClient>(result, kName, "getPreparationQueue");
        return GraphicsQueueClient(result);
    }

    [[nodiscard]] GraphicsQueueClient getPipelineQueue() const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getPipelineQueue(self, &result, failure.getError());
        failure.check(code, kName, "getPipelineQueue");
        failure.requireWhole<GraphicsQueueClient>(result, kName, "getPipelineQueue");
        return GraphicsQueueClient(result);
    }

  private:
    const HaylenGpuDeviceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::gpu
